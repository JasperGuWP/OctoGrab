# 08 — 设置窗「连接」类：下载代理 + 并发数 + 限速

**What to build:** 设置窗加第六类「连接」：下载代理（https/SOCKS5，地址/端口/账号/密码，
对齐 4KVD+ Preferences>Connection）、同时下载数（现固定 3，可调）、限速（yt-dlp --limit-rate）。
下载代理只作用于 yt-dlp 下载进程，与微信系统代理（抓包用）互不干扰——边界写进卡面说明。

**Blocked by:** 无

**Status:** done

- [x] 设置窗第六类 NavItem + CategoryPage（照 v0.2 票 02 形状）；QSettings 持久化
      （密码明文照 dtk key 先例，卡面注明）
- [x] yt-dlp --proxy/--limit-rate 接线；并发上限进服务层队列（现硬编码 3 收进配置）
- [x] 代理测试连接按钮（照 dtk 卡先例）可选，grilling 定
- [x] 抖音/微信/dtk 路不受下载代理影响（各自上游机制），卡面说明如实
- [x] 测试先红后绿 + 全量 ctest 绿 + 真窗口浅深两主题验收 + 注册表快照比对
- [x] ui.md 骨架 6 五类→六类、AGENTS.md 回写

## Comments

### 2026-12-10 — 立票依据

plan.md F6/F7/F8，用户 D4 勾选。限速在 4KVD+ 未确证（旧版有），照做不照抄。

### 2026-12-11 — grilling 七问定案（用户逐题确认）

事实底座（代码查证，非决策）：并发硬编码 `kMaxConcurrentDownloads = 3`
（applicationservice.cpp:23），pumpQueue 每轮重算（:778），队列跨后端共用；yt-dlp 参数
是纯函数 `ytdlp::resolveArguments` / `downloadArguments`，扩参照钉死/字幕先例可测；
基础层无 SpinBox（有 ComboBox/TextField/Switch）；dtk 测试连接先例结论
untested/testing/ok/failed 留卡上、改输入清回未测试；微信代理是系统代理
（注册表 ProxyEnable/ProxyServer，抓包用），与本票应用内下载代理完全两层。

1. **代理作用域 = 解析 + 下载都走**（反转票面「仅下载进程」措辞）：resolveArguments
   与 downloadArguments 都接 --proxy——会配代理的用户几乎都是直连不通的网络环境，
   解析不走代理则第一步就失败。封面抓取（CoverFetcher）、供给更新、转换队列不在
   作用域（失败照既有静默政策）；抖音/微信/dtk 各自上游机制不受影响，微信系统代理
   互不干扰的边界写卡面。
2. **测试连接按钮 = 建**：QNAM + QNetworkProxy 按已提交字段配代理，GET
   `https://www.youtube.com/generate_204`（YouTube 自家连通探针，返回 204 零页面开销，
   测的正是 yt-dlp 要打的域），10s 超时；结论话术照 dtk 卡形状，改任一代理字段清回
   未测试。如实记局限：测「代理可达 + 鉴权通过」，非 yt-dlp 进程端到端（yt-dlp 自带
   HTTP 栈）；真 yt-dlp --simulate 探针最忠实但秒级慢、得选「永远在」的探针视频，不值。
3. **并发数 = 1–8 默认 3，现成 ComboBox**（设置窗盒子变体，不新建 SpinBox）；生效
   即时——调大即泵队列多起、调小不取消在飞自然跑完落到新上限；作用域是服务层全局
   队列四后端共用；键 `download/maxConcurrent`。
4. **限速 = TextField 自由输入，空 = 不限速**：认纯数字或 K/M 后缀（大小写不敏感、
   允许小数，照 yt-dlp 语法），占位示例「如 500K 或 2M，留空不限速」；非法输入
   （abc、5G 等）红字细行、不生效不持久化，改合法即清。仅 yt-dlp 下载进程
   （解析不加，元数据量小）；--limit-rate 是每进程限速，**每任务口径卡面写明**
   （并发 3 × 限速 2M = 总吞吐最高 6M），不装作全局限速；抖音/微信/dtk 上游无此
   能力卡面如实。键 `download/limitRate` 存规范化字符串。
5. **代理卡形状 = Switch + 类型 + 四字段，A 案非法处理**：启用 Switch + 类型
   ComboBox（**HTTP/HTTPS/SOCKS5 三项，默认 SOCKS5**——比照做不照抄多收 HTTP：
   本地 Clash 类混合端口最常见形态，yt-dlp 原生认 http://，两项会挡掉这类用户，
   偏离 4KVD+ https/SOCKS5 的理由记此）+ 地址/端口/账号/密码（账密可空 = 无鉴权，
   密码 TextField 掩码显示、QSettings 明文照 dtk key 先例卡面注明）。A 案：非法
   输入（地址空/端口非 1–65535）红字不提交不持久化、保留上次合法值生效（照 dtk
   地址先例）；Switch 仅「从未配好过」时灰 + 原因细行（照票 05 嵌入开关缺 ffmpeg
   先例）——杜绝「开了代理却静默直连」的隐私泄漏式失败。
6. **持久化与生效 = 八键住 download 组，起进程时读值**：proxyEnabled/proxyType/
   proxyHost/proxyPort/proxyUser/proxyPassword/maxConcurrent/limitRate 全住
   `download/`（照 audioFormat 先例）；初值取一次、editingFinished 提交、关即藏保
   未提交输入（照 dtk/yt-dlp 覆盖框先例）；生效不做逐条派发承诺——代理是网络环境
   不是内容属性，解析/下载各自起进程时读当前持久化值，在飞进程不受改动影响。
7. **左栏位置 = 「连接」插第 2 位**（常规后、yt-dlp 前）：跨后端通用下载设置与常规
   同属「非后端」组，符合 4KVD+ General→Connection 顺序感；后端四类相对序不动；
   页内一张连接卡（代理节 + 并发 + 限速），无状态卡（四张卡仍各归后端类）。

验收照票面既有清单：先红后绿 + 全量 ctest + 真窗口浅深两主题 + 注册表快照比对 +
ui.md 骨架 6 五类→六类 + AGENTS.md 回写。

### 2026-12-11 — 落地记

提交哈希：d3625e9（2026-12-11 /implement 指令提交，未推送）。

按七问定案全量落地。形状：左栏六类（「连接」插第 2 位，key `connection`，后端四类
pageIndex 顺移 2–5），页内一张 Card（代理节 + 并发 + 限速三节，CardTitle 16px 内联
component）；core 新增 `ProxyProbe`（QNAM + QNetworkProxy，GET generate_204，10s
超时可注入；407/代理拒连/其它网络错/非 204 各有翻译话术）；ytdlpoutput 新增
`ProxyType`/`proxyTypeName`/`proxyTypeForName`/`proxyUrlFor`（A 案校验 + userinfo
percent-encode）/`normalizeLimitRate`（正则 `^\d+(\.\d+)?[kKmM]?$`，空=不限速合法、
后缀统一大写），`resolveArguments`/`downloadArguments` 尾部加默认参（照钉死/字幕
先例，既有调用零改动）；适配器 `setProxyUrl`/`setLimitRate` 成员起进程时读；服务层
`setMaxConcurrentDownloads`（qBound 1–8，setter 里 pumpQueue——调大即起、调小在飞
自然落）。AppSession 八键住 download/ 组、提交校验（host/port 各自借 proxyUrlFor
单维裁剪）、改字段清测试、load 时 host+port 一起过校验才认 + 启用位只在配好过时认
（手改注册表不发明半配置）；限速 load 再规范化一次（手改坏值按不限速）。

测试先红后绿：tst_ytdlpadapter +7、tst_applicationservice +4、新 tst_proxyprobe 10
（loopback 假代理三角色：origin/HTTP 代理/SOCKS5 真握手含 RFC1929 凭证子协商；
407 挑战 Qt 自动用 QNetworkProxy 凭证应答——假服务器认头须不分大小写，Qt 发小写
`proxy-authorization`，首版大小写敏感假红修掉；假服务器成员声明序=析构逆序，
server 最后声明最先析构否则 disconnected lambda 摸已销毁哈希表段错误；
重测旧结论不落地一条先红后绿）。
样张 +2/主题（连接卡已配好/从未配好两态，expected 62→66）+ 外壳样张六类。
全量 ctest 17/17。

真窗口浅深两主题验收（隔离库 build/accept-08-lib 验后整删）：六类导航连接第 2、
深色卡渲染、Switch 灰+原因、非法端口 99999 红字且 download 节不落盘、合法提交亮
开关与测试钮、开态绿轨道、测试中 accent→死代理「连不上代理服务器…」danger、
限速 5G 红字 / 2m 规范化 2M 落盘、并发 5 落盘（REG_DWORD）、改账号清测试结论、
密码掩码+明文落盘+清空删键。**代理接线双向实锤**：启用死 socks5 端口粘 YouTube
链接解析失败「连不上这个平台」（--proxy 真进了解析进程），关代理重粘解析成功
出元数据与封面。浅色两窗正确；重启读回全对（限速显规范化 2M 非输入原文、批次散、
测试回未测试、浅色持久）；主题回跟随系统深色复原。注册表终态与基线逐字
IDENTICAL（验收新建 download/library 键删净；proxyPid 等既有键未动）、剪贴板
清空（原内容不可知如实记）。

如实记：①测试连接成功路（真代理返回 204）真窗口未验——本机无代理在跑，ok 路由
loopback 假代理测试覆盖（HTTP/SOCKS5/鉴权三路）；真窗口验的是失败路与状态机。
②并发队列语义（调大即泵/调小自然落）与 --limit-rate 真下载进程由自动化覆盖，
真窗口只验持久化与接线（未跑批量真下载）。③自动化点选并发下拉曾误中 7（元素
下标对位偏差，非应用缺陷），坐标复点 5 修正。

文档：ui.md 骨架 6 五类→六类 + 新增骨架 18 + 批量并发句校准（十四处→十八处表态）、
CONTEXT.md +下载代理/同时下载数/限速词条、AGENTS.md 现状回写、不立新 ADR
（照票 01–07 先例）。

### 2026-12-11 — code-review 两轴记录

Standards 轴无硬违规；修一条判断性（proxyTestKey Q_PROPERTY 无 QML 消费方，收私有），
四条留观有先例背书：tone→颜色映射与 dtk 卡同形（照先例抄的第二份，第三个测试连接
出现再提共享）、1–8 边界分层散落（服务层不信任界面是既有政策）、占位值借 proxyUrlFor
裁单维（有 WHY 注释）、downloadArguments 默认参增长（照钉死/字幕先例）。

Spec 轴修四条：①陈旧探针结论复活——ProxyProbe 加代际守卫 + 重测中止旧回复 +
总时长截止 QTimer（setTransferTimeout 是空闲超时，慢滴答可拖过 10s），AppSession
加配置代际（clearProxyTest 递增、tested 对代际不符即弃）；新测试
staleConclusionDoesNotLandAfterRetest 先红后绿，真窗口复验（不可达 IP testing 中
改端口，13s 后结论仍未测试不复活）。②账密首尾空格被静默修剪——提交与读侧改原样
（真窗口验 " s p " 5 字符原样落盘）。③host/port 红字共槽互相清——拆按字段各持
（真窗口验合法地址提交后端口红字仍在）。④落地记测试计数失实（11 是含 init/cleanup
的 QTest 总数）改按测试函数数记。复验后全量 ctest 17/17、注册表终态与基线再次
IDENTICAL（第二轮隔离库 build/accept-08b-lib 验后整删）。