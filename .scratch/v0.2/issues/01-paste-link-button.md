# 01 — 粘贴入口改一键按钮：工具条「粘贴链接」读剪贴板直接进解析链路

**What to build:** 撤掉主窗顶部常驻输入框 + 「解析」按钮那一行，换成工具条最左端一颗
Primary「粘贴链接」按钮：点击读剪贴板、提取第一条 http(s) 链接、递给既有
`AppSession::resolveUrl` 链路。下不下载照「解析后自动下载」勾选框（默认勾上 = 开箱一键下载）；
勾选框挪到按钮之后、类型之前。顶部只剩工具条一行（与 4K Video Downloader+ 参考图同构）。
Ctrl+V 从「聚焦粘贴框」改为直接触发粘贴。服务层 / 适配器 / 解析窗 / 直投 / 自动下载状态机零改动。
ui.md 骨架 1「粘贴入口是常驻输入框」定案随本票反转。

**Blocked by:** 无（v0.1 票 01–23 已收口，本票是 v0.2 首张后补交互票）

**Status:** done

- [x] Main.qml：独立粘贴行（TextField + 解析按钮 + notice）整行撤掉；「粘贴链接」Primary
      按钮进工具条最左端（类型之前），解析中内联 loading「解析中…」+ 禁用（ui.md 加载态契约）；
      可用性只看 yt-dlp 就绪且不在解析中，不看剪贴板内容
- [x] 「解析后自动下载」CheckBox 挪到按钮之后、类型之前，标签与行为不变（不新增 Switch）；
      「待挑选 N 条」芯片留工具条右端原位（保存位置之后、微信芯片之前）
- [x] notice 改工具条下方一条只在非空时出现的细行，tone 配色契约不变
- [x] AppSession 新增薄方法（Q_INVOKABLE）：读剪贴板（QClipboard 已在用）→ 提取第一条
      http(s) 链接 → 调既有 resolveUrl；空 / 提不出链接 → notice
      「剪贴板里没有链接。先复制一条视频链接再点。」不监听剪贴板，不点不读
- [x] 链接提取是独立纯函数（无 GUI 可测）：分享口令（链接夹在中文推广文案里）能提出链接；
      多条链接只取第一条（v0.1 一次一条契约不变）；一条都提不出返回空
- [x] Ctrl+V：主窗里直接触发粘贴（等于点按钮）；搜索框聚焦时不抢（真粘贴进搜索框，
      顺带填掉现在搜索框被抢的坑）、设置页开着时不抢
- [x] TextField 基础组件保留（搜索框在用）；canvas.inset token 保留（搜索框在用）
- [x] 工具条收缩政策（两轮真窗口验收 + 用户反馈定型，grilling ② 措辞随校准）：第一轮防溢出
      （芯片出现时右端被推出窗）；第二轮防饿死（保存位置盒缩成一条缝，用户指示缩短类型/档位）。
      定型：类型/档位紧凑固定宽 Theme.toolbarTypeSelectWidth=110 / toolbarTierSelectWidth=130；
      格式下拉 fillWidth + 上限 toolbarFormatSelectWidth=140 + 下限 toolbarSelectMinWidth；
      保存位置盒 fillWidth + 可读下限 toolbarSelectMinWidth=120。ui.md 骨架 1 随记
- [x] 明确不做：剪贴板监听 / 提前禁用、多链接批量、就地编辑链接（输入框撤掉后改链接回源头
      改再复制）、解析窗加粘贴入口、服务层任何改动
- [x] 文档：ui.md 骨架 1 反转（记录理由：一键流程优先，就地修复让位）、骨架 9/11 列位随改、
      骨架 10「解析按钮」措辞随改、无障碍 Ctrl+V 条款随改；CONTEXT.md「直投」词条
      「解析按钮」措辞随改、新增「分享口令」词条；不立新 ADR（可逆、ui.md 修订自身记录理由）；
      .scratch/v0.2/spec.md 补最小 spec（继承 v0.1，票面即该票 spec）
- [x] 测试：链接提取纯函数矩阵（干净链接 / 分享口令 / 多条取首 / 无链接 / 空串 /
      ASCII 包裹符与句尾标点 / scheme 大小写）；视觉契约那半随校准——新形状的组合住
      app 层 Main.qml（进不了无 GUI 测试，票 16 G1 / 票 19 同款代价），组件级契约
      （Button primary / CheckBox）既有测试已覆盖，组合形状由样张浅深两主题 + 真窗口验收兜；
      样张加 ticket01-paste-entry 两态列（expected 42→44）；AppSession 剪贴板接线由真窗口验收兜
- [x] 全量 ctest 16/16 绿；真窗口验收浅深两主题：复制干净链接点按钮一步下载、复制分享口令点按钮
      一步下载、空剪贴板 notice（浅深各一）、勾选框关掉后单条开窗挑选 + 覆盖入口回来（抖音行
      三候选下拉）、合集开窗由既有服务层测试覆盖（解析窗状态机零改动）、抖音直投照旧（URL-only
      载体行 + 真门禁话术）、Ctrl+V 直接触发、搜索框里 Ctrl+V 是真粘贴、注册表终态与验证前快照
      逐字一致（library/download 两验收期临时键经用户批准删除复原）

## Comments

### 2026-11-24 — grilling 定案（六问）

用户原始想法：「顶部做成这种吧，点击粘贴并下载按钮就好了，不需要一个输入框然后再点击解析。
你研究一下改动大不大」（附 4K Video Downloader+ 参考图）。
事实先行：入口只是把字符串递进 `AppSession::resolveUrl`（appsession.cpp），单条/合集分岔、
自动下载、直投、解析窗全在既有状态机里，服务层零改动；`QClipboard` 已 include（复制库路径在用）；
没有测试直接耦合 urlField；但 ui.md 骨架 1 明文定过「常驻输入框，不是读取剪贴板的按钮」，
本票是有意识地反转它。

六案逐问定案：① 按钮照「解析后自动下载」开关走、文字叫「粘贴链接」（不说比实际更宽的话；
开关默认勾上 = 开箱一键下载，关掉恢复两步挑选，票 16 / ADR-0009 的覆盖逃生门原样保留）；
② 并进工具条一行、独立粘贴行撤掉（与参考图同构；notice 改工具条下方非空才出现的细行；
保存位置 fillWidth 先收缩，1280 默认宽摆得开）；③ 勾选框挪到按钮旁（它管的就是按钮的行为，
 adjacency 把关系说清；仍 CheckBox 带标签，不新增 Switch 基础控件）；④ Ctrl+V 直接触发粘贴
（比「聚焦后再 Ctrl+V」少一步；搜索框聚焦 / 设置页开着不抢——现状只排除粘贴框自身聚焦，
搜索框被抢是既有坑，随本票填掉）；⑤ 分享口令提取第一条 http(s) 链接（输入框撤了之后
手工删中文的自救路没了，而「App 分享→复制→粘贴」恰是一键流程最常见来源；多条取第一条，
v0.1 一次一条不变）；⑥ 不监听剪贴板、点了才报（不点不读，避免系统剪贴板访问提示与常驻监听
复杂度；按钮可用性只看 yt-dlp 就绪且不在解析中）。

随案默认（用户确认）：合集仍开解析窗、直投 / dtk 分岔不动；TextField 组件与 canvas.inset
保留（搜索框在用）；不立新 ADR（三条标准不占：可逆、ui.md 修订自身记录理由）。
用户另定：开 `.scratch/v0.2/` 新 feature 目录，本票编号 01（v0.1 票 01–23 的续篇）。

### 2026-11-24 — 落地记

**实现形状**：core/服务层零改动。src/app 新增 pastedlink.h/cpp 纯函数
`extractFirstHttpUrl`（ASCII URL 字符白名单正则、scheme 大小写不敏感、句尾 `.,;:!` 修剪、
括号引号不收），照 tierchoices 先例只依赖 QtCore、.cpp 直接编进新测试 tst_pastedlink（7 条）。
AppSession 加 `pasteAndResolve()` 薄接缝：QClipboard 读文本 → 提取 → 既有 resolveUrl；
空/提不出 → notice 一句。Main.qml 撤独立粘贴行，Primary「粘贴链接」进工具条最左端
（内联 loading「解析中…」），CheckBox 紧跟按钮，notice 细行住工具条下方非空才出现；
Ctrl+V 改直接触发（搜索框聚焦/设置页不抢，顺带填掉搜索框被抢的既有坑）。

**真窗口验收抓到的两件事**：① 工具条溢出——芯片出现时右端微信芯片/设置被推出窗外
（改动前左端没有按钮+勾选框那 ~196px，刚好摆得下）。grilling ② 原话「保存位置 fillWidth
先收缩」前提被实测推翻：RowLayout 只压 fillWidth 项，只缩保存位置盒不够。修法：三颗下拉
fillWidth + 上限 implicitWidth + 下限 Theme.toolbarSelectMinWidth=120（照票 20
provenanceColumnWidth token 先例，按最坏摘要「MP4 · H.265」实测预留），保存位置盒
minimumWidth 0；宽时不 stretch。ui.md 骨架 1 与 grilling ② 措辞随校准。② 直链 mp4 的
content_id 取文件名：三条不同 query 的同名 clip 链接被去重吸收成「没有新条目」——既有去重键
行为不是本票缺陷，换 clip2/clip3 不同名继续验。

**验收证据**（浅深两主题，夹具库隔离 + 本地 8765 假媒体服务）：干净链接/分享口令点按钮
一步下载入库（yt-dlp 出处徽章）、空剪贴板 notice 两主题、关开关单条开解析窗（本次 1 条·已选 1 条
+ 下载所选）、关即藏芯片「待挑选 1 条」、抖音直投 URL-only 载体行 + 真门禁话术 + 出处三候选
覆盖下拉、Ctrl+V 直接触发入库、搜索框 Ctrl+V 真粘贴（列表过滤生效）、深色工具条与 notice、
主题切回跟随系统；注册表终态与验证前快照逐字一致（library/download 两验收期临时键经用户
批准删除）。样张 ticket01-paste-entry 浅深两张（静置/解析中两态），expected 42→44。
全量 ctest 16/16。

**code-review 两轴**：Standards 轴——v0.2 缺 spec.md 已补最小 spec（继承 v0.1）；收缩政策
三处重复 + 裸 120 收进 Theme token；ADR-0009/0010「解析按钮」措辞漂移记一笔不动 ADR
（决策未变、ADR 是历史文档，repo 先例只在决策变化时加修订段）；gallery 两 Strip 重复与
pasteAndResolve 薄接缝保留（既有样张风格 / spec  overrides  Middle Man）。Spec 轴——
正则吞 ASCII 句尾标点/闭引号、scheme 大小写敏感是真缺陷，红绿修（矩阵 +3 条）；
五处过时注释（TextField.qml / appsession.h ×2 / SettingsPage.qml / Main.qml）随改；
视觉契约机器可查半随校准：组合住 app 层 Main.qml 进不了无 GUI 测试（票 16 G1 / 票 19 同款
代价），组件级契约既有测试已覆盖，组合形状由样张 + 真窗口兜。

**未做照票面**：剪贴板监听、多链接批量、就地编辑、解析窗粘贴入口、服务层改动。
**环境随修**：CMakeUserPresets.json（Qt Creator 生成、不入 git）里 `"inherits": null`
是 CMake 3.30 无效语法、挡住所有 preset，删该行修复。

### 2026-11-24 — 用户验收反馈第二轮：保存位置被挤变形

用户真窗口截图：保存位置盒缩成一条缝（只剩箭头），类型/档位仍占 200 隐式宽。
根因：第一轮收缩政策里四件 fillWidth 的收缩分配不均——路径盒 preferred 大、min 0，
吸收几乎全部收缩量被饿死；只防了溢出没防饿死。用户指示「适当缩短类型和档位的菜单腾空间」。
定型：类型/档位改紧凑固定宽 Theme.toolbarTypeSelectWidth=110 / toolbarTierSelectWidth=130
（按最长标签「视频」/「最高可用」12px 字实测预留，不参与收缩也不 stretch）；格式下拉保留
fillWidth+上限 implicitWidth+下限 toolbarSelectMinWidth；保存位置盒加可读下限
toolbarSelectMinWidth=120（中间省略后还读得出盘符与尾段）。复验：1183 无芯片与芯片两种
状态保存位置可读、右端芯片/微信/设置齐全；用户截图里那枚竖条异物随路径盒饿死一起出现、
修复后消失（饿死盒的残影）。注册表复验后再次复原（download 键经用户先前批准的同范围删除）。
ui.md 骨架 1 收缩政策句与 AGENTS.md 现状行随本轮校准。

### 2026-11-24 — 用户验收反馈第三轮：解析窗工具条同病

用户真窗口截图（902 宽解析窗、5 条批次）：保存位置盒同样被挤成「C…b」。解析窗工具条与主窗
是镜像关系（ADR-0011），第二轮政策只改了 Main.qml 漏了镜像。ResolveWindow.qml 照搬同一套：
类型/档位紧凑固定宽、格式 fillWidth+上限 implicitWidth+下限 toolbarSelectMinWidth、
保存位置盒可读下限。真窗口复验 902 宽：保存位置整段可读（C:/Users/qiu…eos/OctoGrab）、
四件下拉齐全。注册表复验后再次复原（download 键同批准范围）。ui.md 骨架 1 政策句补「解析窗镜像同款」。

### 2026-11-24 — 用户验收反馈第四轮：格式下拉也让位

用户指示格式下拉也变窄腾空间给保存位置，两窗都要。格式保留 fillWidth 可收缩（芯片态窄宽度
靠它余量吸收），上限从 implicitWidth(200) 改钉 Theme.toolbarFormatSelectWidth=140
（最长摘要「MP4 · H.265」12px 字约 78 + padding 24 + 箭头 12 + 间距 4 = 118，留余量），
下限仍 toolbarSelectMinWidth。Main.qml 与 ResolveWindow.qml 镜像同改。真窗口复验：
902 宽解析窗保存位置整段无省略（C:/Users/qiuku/Videos/OctoGrab）；1183 宽主窗芯片态
保存位置可读（C:/Use…toGrab）、右端齐全。注册表复验后再次复原（同批准范围）。
ui.md 骨架 1 格式上限措辞随改。