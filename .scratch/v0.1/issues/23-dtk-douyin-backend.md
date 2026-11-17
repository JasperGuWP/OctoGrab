# 23 — dtk 作为可选抖音后端：真解析 + 服务端下载 + 文件取回，路由表可选

**What to build:** 新增 `DtkAdapter`，把用户自托管的 dtk 服务（HTTP API，默认
`http://127.0.0.1:8000`）接成抖音的可选后端：设置页路由默认表的抖音行多出「dtk」，
默认仍是 douyin-downloader。选中 dtk 时抖音**翻回真解析**——单条链接出带标题/封面/作者
的条目、作者主页链接 cursor 翻完全部页出整批（图文/直播过滤），开解析窗、反选、自动下载
开关照常规平台运转；下载走 dtk 服务端下载（`POST /downloads`，`skip_existing: true`）+
轮询进度 + `GET /downloads/{id}/files/{name}` 取回文件进临时区，入库接缝（封面转正、首帧、
格式转换）一字不动。设置页新增 dtk 卡（地址 + API key + 测试连接），不托管供给。
档位如实全灰（dtk 下载无质量参数）。不自动回退、本票不建取消、只接抖音。
ADR-0010 修订为「直投只在路由到 douyin-downloader 时成立」。十一问定案与实测证据见 Comments。

**Blocked by:** 无（01–22 已收口；依赖票 18 解析窗、票 21 封面、票 22 转换的既有接缝，均不动）

**Status:** done

- [x] core：`BackendId` 加 `Dtk`，`backendName` = `"dtk"`（名字持久化照既有约定，
      sidecar 出处与徽章显示用），`backendIdForName` 认回
- [x] core：`DtkAdapter`（QNAM 异步 HTTP，照 HttpTransfer/CoverFetcher 先例；测试注假
      dtk 服务不联网）：
      - `accepts()` 只认抖音 URL（含 v.douyin.com 短链）；tiktok/bilibili 不认
      - `resolve()`：先认链接形状（短链可能指向视频或主页，`GET /tools/parse-url` 或
        `POST /parse` 识别，实现期实测选型）；单条 → `GET /douyin/video`；主页 →
        `GET /douyin/user/posts` cursor 循环翻完全部页（`has_more`/`cursor`），
        `image_album`/`live` 过滤出批次；单条解析出图文帖 → 可读失败话术；
        中途某页失败 → 整次解析失败（不交付部分批次）
      - `canResolve()` 真、`resolvesToUrlOnly()` 假（真解析，不再有 URL-only 载体行）、
        `fallsBackToGeneric()` 假（抖音必败账没变，ADR-0010 的回退条款沿用）
      - `download()`：`POST /downloads`（platform+content_id，`skip_existing: true`）→
        轮询 `GET /downloads/{id}`（progress.bytes/bytes_expected/bytes_per_second →
        `DownloadProgress`，数值照报不补间）→ state=done 后逐文件
        `GET /downloads/{id}/files/{name}` 取回临时区（video.mp4 必取；cover.jpeg 的处置
        见 Comments 实测记）→ `DownloadOutcome` 一条产物、元数据用解析时已得的条目；
        逐条下载各报各的进度，一条败不连坐其他条
      - 失败话术按 dtk 稳定错误码翻译（UNAUTHENTICATED/连不上/NOT_FOUND/平台拦截等，
        两句封顶照 ui.md，不贴原始码）；服务不在跑/key 失效/未配置 → 可读失败
        （照 douyin-downloader「目录为空是合法状态」先例）
      - `TierSupport`：质量阶梯与音频全灰 + 原因短语（dtk 下载端点无质量参数，
        解析返回的 streams 多档选不了——「选了但没兑现」是撒谎形状）
      - `?wait=` 上限 30 秒（实测 400）：解析可用 wait=30 减少轮询，202 回落任务轮询；
        轮询间隔与超时实现期定，单条下载超时照项目先例给足（dtk 侧下载可能慢）
- [x] 路由：Router 抖音行可选 dtk（`setDefaultBackend` 现成机制），默认不变；
      手动覆盖逃生门自动获得 dtk 选项；未配置时选 dtk 合法、动作时可读失败
- [x] 设置页：dtk 卡（BackendStatusModel 压平 + BackendStatusCard 或新卡形状）：
      服务地址（默认预填 `http://127.0.0.1:8000`）+ API key 输入 + 「测试连接」
      （拿 key 打 `GET /system/status`，如实报连通/鉴权/版本）；无安装按钮、
      无供给触发；地址与 key 存 QSettings（明文，照项目现有持久化）
- [x] 服务层：dtk 路由下抖音走常规解析路（解析窗、批次、反选、自动下载开关、
      单条「芯片报解析、结果才开窗」照 ADR-0011 修订后语义）；douyin-downloader
      路由下直投形状一字不动；去重键 platform+contentId 不变（dtk content_id 就是
      aweme_id，跨后端同键吸收成立，实测见 Comments）
- [x] 封面：解析返回的 cover URL 走票 21 CoverFetcher 既有路（解析时抓、入库转正），
      契约不动；dtk 服务端也下 cover.jpeg，是否改取服务端份实现期权衡（见 Comments），
      不新造契约
- [x] UI：档位灰掉态 + 原因。实现期定案走票 06 既有逐项 `disabledItems`+`detailTexts` 机制
      （质量阶梯每一项与音频点不动、原因随项显示在下拉里，与 douyin-downloader 灰档同款），
      **不**照票 22 整盒 interactive+tooltip——档位盒还能打开看每项原因，整盒灰掉是
      FormatSelect 的形状（ADR-0015 §4 / ui.md 骨架 14 同记，票面原措辞随校准）；
      出处徽章 `dtk`（ProvenanceBadge 形状不动，出处列宽 provenanceColumnWidth 按最坏内容
      重测——dtk 名短不超现有档，列位对齐样张加 dtk 行验过）
- [x] 测试：tst_dtkadapter（假 dtk 服务：解析形状/主页翻页/图文过滤/中途页失败/
      下载轮询/进度映射/文件取回/错误码翻译/未配置失败/wait 上限）；
      tst_applicationservice（dtk 路由真解析不开载体行、直投路零回归、逐条下载、
      失败不连坐、同键吸收）；视觉契约（dtk 卡、档位灰掉 tooltip、路由下拉）；全量 ctest 绿
- [x] 真窗口浅深两主题验收（注册表快照/逐字复原、夹具库隔离）：dtk 卡配置/测试连接、
      路由切换、单条真解析开窗、主页批次（可小作者）、真下载取回入库闭环、
      灰掉档位真鼠标 tooltip、失败路（停服务/错 key）话术、douyin-downloader 路零回归
- [x] 文档：ADR-0015（dtk 接入与路线选择）+ ADR-0010 修订段（直投条件化）+
      CONTEXT.md 正典词（dtk/服务端下载/取回）+ ui.md（dtk 卡、档位灰掉）+
      AGENTS.md 现状行 + 票置 done 附落地记
- [x] 明确不做：tiktok/bilibili 接入、图文帖下载、取消机制（dtk 有 DELETE /tasks/{id}
      与 DELETE /downloads/{id}，记落地记留给将来机制票）、质量选择、托管供给/安装、
      自动回退、key 加密存储、存量库迁移

## Comments

### 2026-11-17 — grilling 定案（十一问）

用户原始想法：「抖音后端能接入这个吗 http://127.0.0.1:8000/endpoint-access」，
探明是 dtk（自托管抖音/TikTok/B站数据 API）后明确：「我是想完全使用 dtk 作为抖音后端，
解析下载什么的都用 dtk 但是设置内应该可选」。

事实先行：设置页已有路由默认表（SettingsPage.qml，`ApplicationService::setDefaultBackend`
现成）；ADR-0010 直投契约是按 douyin-downloader「一跑就是下载」的能力账写的；
dtk 全部数据端点要 `X-API-Key`（实例 demo 已关）；`DownloadRequest` 无质量参数
（openapi 核实）；`ContentKind` 有 video/image_album/live。

十一案逐问定案：

1. **切换机制**：复用路由默认表，`BackendId` 加 `Dtk`，抖音行可选，默认仍
   douyin-downloader。否决独立开关（第二套路由事实来源会打架）。
2. **下载路径**：dtk 服务端下载 + 文件取回进临时区。否决「dtk 只解析直链、OctoGrab
   自己下」（绕开 dtk 身份池赌 CDN 直链可下，正是票 17 yt-dlp 恒 403 的同款赌局；
   dtk 有 /tools/sign 端点就是签名存在的证据）。代价：文件双份落盘（dtk 媒体卷 +
   OctoGrab 库），下完即取回不受 dtk 媒体淘汰影响。
3. **解析语义**：选 dtk 时抖音翻回真解析（单条出元数据、主页出批次、开解析窗），
   ADR-0010 修订为「直投只在路由到 douyin-downloader 时成立」。否决保持直投形状
   （白扔 dtk 元数据能力）。界面行为随路由分岔是如实反映两个后端能力差。
4. **主页深度**：cursor 翻完全部页，主页 = 整批语义不缩水、不加旋钮。大作者解析可能
   几分钟，dtk 列表缓存 5 分钟 TTL 让重解析便宜。
5. **配置面**：设置页 dtk 卡（地址预填 127.0.0.1:8000 + API key + 测试连接打
   /system/status），照 douyin-downloader 自备模式但更轻——不安装不启动不供给，
   服务不在跑如实报连不上、动作可读失败。key 存 QSettings 明文照项目现有持久化。
6. **档位**：质量阶梯与音频全灰 + 原因 tooltip（照票 22 interactive 机制）。
   否决沿用 douyin-downloader 阶梯（每档都是谎）。解析返回 streams 有 13 档但下载
   端点选不了，灰掉是如实反映。
7. **回退**：不自动回退（yt-dlp 对抖音必败账没变；跨语义回退 douyin-downloader 会
   把元数据行突然变载体行形状）。手动覆盖与路由表仍是逃生门。dtk 的韧性靠它自己的
   身份池/代理轮换在服务内解决。
8. **翻页中断**：整次解析失败、不交付部分批次（契约无部分结果形状，部分冒充全部更危险）；
   重试靠 dtk 列表缓存省上游调用。
9. **取消**：本票不建（票 17 否过的机制级新面不塞进后端接入票）；dtk 取消端点现成，
   记落地记留给将来机制票。
10. **范围**：只接抖音（tiktok/bilibili 另开票）；image_album/live 过滤出批次
    （现有 douyin-downloader 也只认视频），单条图文链接可读失败不静默吞。
    否决图文下载（媒体库形状大改）。
11. **重复下载**：`skip_existing: true`（删库重下/换库目录时 dtk 侧秒回，媒体被淘汰
    时它自己重取）；后端名 `dtk`（后端名就是上游项目名约定）；主页批次逐条下载
    （dtk 无批量下载端点，每条一个任务、各报各进度、一条败不连坐——比整 run 更细，
    白送的改善）。

自动推论（既有机制直接吃）：封面走票 21 CoverFetcher；格式转换票 22 入库前接缝照旧；
dtk 路由下抖音不再有 URL-only 载体行；去重键不变。

### 2026-11-17 — 实测证据（用户实例，key 全权限，v5.1.11）

用户给了实例 API key（全权限；key 本身不入仓库不入记忆，运行时由用户在设置页填）。
实测链接 `https://v.douyin.com/uzkhDqAAhg8/`（用户给），全部成立：

1. **文件取回端点成立（路线前提）**：`POST /downloads`（skip_existing:true）→ 202 带
   download_id/task_id，planned 两件 `video.mp4` + `cover.jpeg`；约 2 秒 done；
   `GET /downloads/{id}/files/video.mp4` → 200、19156365 字节、sha256
   `3119c9fc…f9f1` 与下载行自报逐字一致；cover.jpeg 同样取回成功（38887 字节）。
   POST 文档那句「files never served back through this API」与事实不符，取回端点真能用。
2. **content_id 就是 aweme_id**：`7708289607217043155`（19 位字符串），与
   douyin-downloader 同键，跨后端库吸收成立。
3. **解析形状**（`GET /douyin/video?url=…&wait=30`）：顶层 kind/title/author/
   platform/content_id/web_url/created_at/duration_ms/description/stats；
   `media.video`（url + urls 三镜像 + width/height/format mp4/watermark:false/
   size_bytes）；`media.covers` 三张（url + urls，带 x-expires 签名）；
   `media.streams` 13 条（1080p 最高、一条 720p 带水印，bitrate/size_bytes 齐）——
   但下载端点无质量参数，streams 选不了。author.sec_uid 可推主页。
4. **主页批次形状**（`GET /douyin/user/posts?sec_user_id=…&count=5&wait=30`）：
   `items + cursor + has_more`；count=5 实回 6 条（count 是约数）；批次里混着
   `image_album`（实测见一条），过滤定案必要。author_posts 能力 login:preferred
   （游客身份池可用，实例 douyin 池 8 活跃）。
5. **wait 上限 30**：wait=50 → 400 INVALID_PARAM（details.max=30）。
6. **进度字段**（openapi 文档，本次下载太快未活观察到 running 态）：progress 带
   bytes/bytes_expected/bytes_per_second 与逐文件同形，settled 后 null。
   实现期假服务测试覆盖形状，真窗口验收补活观察。
7. **cover.jpeg 的处置权衡**（实现期定）：dtk 服务端已下封面，取回它可避开签名 URL
   过期；但票 21 语义是解析时抓封面供解析窗预览，CoverFetcher 路不动最省。
   倾向：解析窗预览照走 CoverFetcher（远端 URL），入库转正也照旧；dtk 的 cover.jpeg
   不取（少一次请求），除非实测 CoverFetcher 对抖音签名 URL 解不了码再改取服务端份。
8. **链接形状识别**：短链可能指向视频或主页，`GET /tools/parse-url`（识别分享链接）
   或 `POST /parse` 可认——实现期实测选型，不猜。
9. **实例遗留**：本次实测在用户 dtk 实例留了一条归档帖子 + 一份下载（19MB，
   download_id d501c8c0-2f2e-443d-94f2-dd6b29ba5736），未删（用户服务状态，
   删除与否由用户定）。

### 2026-11-17 — 落地记

**实现**：core 新增 `DtkAdapter`（QNAM 异步，照 NetworkTransfer/CoverFetcher 先例）+
`dtkoutput` 纯函数层（信封拆解/链接识别/条目映射/翻页 cursor/视频文件名与 sha/进度映射/
档位全灰/错误码话术，照 douyinoutput 先例分开好测）。`BackendId` 加 `Dtk`（名字 `dtk`，
`backendIdForName` 认回）。路由/服务层**零改动**：`Router::setDefaultBackend` 与
`candidateBackends` 现成，dtk 注册后抖音行自动多候选、默认仍 douyin-downloader；
`resolveAdapterFor` 按路由选 dtk 时走真解析（`resolvesToUrlOnly` 假）、选 douyin-downloader
时直投一字不动；`fallsBackToGeneric` 假。解析链：`/tools/parse-url` 认形状 → 短链
`needs_expansion` 走 `POST /parse` → 单条 `/douyin/video?aweme_id`、主页
`/douyin/user/posts?sec_user_id&count=50` cursor 翻完全部页（`image_album`/`live` 过滤、
中途页失败整败）；数据端点 `?wait=30`、202 回落 `/tasks/{id}` 轮询（绝对超时不随轮询重置）。
下载链：`POST /downloads`(skip_existing) → 轮询 `/downloads/{id}`（progress 照报不补间）→
done/partial 取 `kind==video&&state==done` 那件、核 sha256、写盘查全长 → 临时区 → 既有入库
接缝（封面转正/首帧/格式转换一字不动）；cover.jpeg 不取（CoverFetcher 既有路，实测抖音签名
封面可解码，未改取服务端份）。设置页第四张 dtk 卡（`BackendCard` 加 configKey/地址/key/
测试结论角色，`BackendStatusCard` 加配置段）：地址预填 127.0.0.1:8000、key 明文 QSettings、
测试连接打 `/system/status` 报连通/鉴权/版本，改地址/key 清回未测试；不托管供给。
档位质量阶梯+音频全灰走票 06 逐项机制（见上 UI 条校准）。

**测试**：tst_dtkadapter 43 例（loopback 假 dtk 服务 fakedtkserver 真跑
QNAM→信封→轮询→取回：单条/短链视频/短链主页/主页翻页/中途页失败/图文失败/202 轮询/
未配置/鉴权/连不上/wait 上限/下载取回/进度/sha 不符/failed/超时/skip_existing/partial 两态/
缺 id/认不出/测试连接两态 + 纯函数矩阵）；tst_applicationservice +8（dtk 真解析非载体/
直投零回归/路由候选/下载入库出处 dtk/同键吸收/不回退/全灰/逐条不连坐）；tst_backendstatus
+3 且三张卡契约随四张更新；tst_visualfoundation +2（dtk 卡配置段/全灰档位）+列位对齐加 dtk
短名行；样张 +2/主题（ticket23-dtk / ticket23-tier-popup）。全量 ctest 15/15 绿。

**真窗口验收（本会话实测，浅深两主题，注册表快照逐字复原、夹具库隔离）**：用户在设置页填
key 后——dtk 卡未测试→测试连接无 key 报「不认这个 API key」（真 401）→填 key 后「已连通 ·
v5.1.11」+可用芯片+版本行；路由表抖音行三候选（yt-dlp/douyin-downloader/dtk）可切换；
粘 `https://v.douyin.com/uzkhDqAAhg8/` 真解析开解析窗（标题/作者/封面/18.3MB/1080p、
出处 dtk+无水印）；解析窗档位下拉全灰每项带原因（真鼠标）；下载所选→服务端下载→取回→
入库，库行已处理+封面，sidecar provenance=dtk、contentId=7708289607217043155（=aweme_id），
取回 mp4 sha256 `3119c9fc…f9f1` 与票面实测逐字一致；切回 douyin-downloader 路由解析同链
只出 URL-only 载体行、不开窗（直投零回归）。验后注册表与快照 diff 为空、夹具库删除、
key 已从注册表清除（不入仓库/记忆）。dtk 实例留一份该视频下载（skip_existing 复用，
删除与否由用户定）。

**code-review 两轴发现已修**：信封拆解与 sha-by-name 移入 dtkoutput（纯函数分离约定）；
删无消费方的 `baseUrl()`/`clearRequests()`（照票 22 删 clear() 先例）；缺 download_id 与
本地认不出各给专用话术（不再借 noVideoFile/伪造 HTTP 码）；202 回落三处收拢成
`requestData`；写盘查全长（截断不入库）；apiUrl 保留 base 路径前缀（反代子路径）；
partial 两态补测试。判断项保留：sanitizedId 与 douyin 同款循环不跨票抽共享（改动范围限本票）、
failureReason 码/状态双 cascades 保留（可读、有测试）、setDtkAddress/Key 孪生保留（小）、
路由下拉不另加冗余视觉测试（候选由服务层测、ComboBox 既有契约、真窗口验过）。

**未做（照票面）**：tiktok/bilibili、图文帖下载、取消（dtk 有 DELETE 端点，留将来机制票）、
质量选择、托管供给、自动回退、key 加密、存量迁移。