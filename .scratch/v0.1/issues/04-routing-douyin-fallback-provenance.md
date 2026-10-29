# 04 — 路由表、抖音默认、失败回退与出处

**What to build:** 路由与回退纵切：平台 → 默认适配器的可配置路由表；抖音默认路由到 douyin-downloader 适配器（单链接）；专用后端失败时自动回退通用后端；条目与界面如实标注出处（实际完成的后端 + 是否无水印）；单条链接可手动覆盖后端。douyin-downloader 目录本票由设置项指定。

**Blocked by:** 02 — YouTube 单链接闭环

**Status:** done

- [x] 粘贴抖音链接默认由 douyin 适配器处理
- [x] 模拟 douyin 失败时自动回退 yt-dlp，条目仍正常入库
- [x] 回退后出处显示 yt-dlp 且标注非无水印；未回退时显示 douyin 与无水印
- [x] 修改路由表后新粘贴按新默认执行
- [x] 单条链接的后端覆盖选择生效
- [x] 主接缝测试以脚本化失败覆盖回退与出处断言

## Comments

### 2026-10-27 — 范围决定：覆盖入口落在条目行「出处」那一格，ui.md 屏幕骨架 2 回写

ui.md 原话是「挂在条目组头部的『出处』文字上就地展开下拉」，但票 03 把解析结果与库条目
合成了一张通栏列表、没有组头部，而新解析的行排在库条目之后——组头部会插在列表中间。
与用户确认后按「行内出处位就地展开」落地：还没下载时元数据行最右那一格显示路由表选定的
后端（可点、带下拉箭头），下载完成后原地换成既成事实（不可点）。ui.md 屏幕骨架 2 已回写，
偏离理由留在契约里。

### 2026-10-27 — douyin 适配器不能只解析，解析让给通用后端

上游 CLI 一跑就是下载，没有「只取元数据」那一步（2026-10-27 读 jiji262/douyin-downloader
核实），让它解析等于偷偷替用户下了一次。所以 `BackendAdapter` 多了 `canResolve()`，
douyin 适配器答 false：抖音链接的**解析**走通用后端，**下载**才轮到 douyin。
两件事分开，所以「解析回退了」不影响下载路由——`resolveFailureFallsBackWithoutChangingTheDownloadRoute`
在主接缝盯着这条。

### 2026-10-27 — douyin 目录的设置项与票 02 的 yt-dlp 路径同一处理

取值顺序 `backend/douyin/directory`（QSettings）→ `OCTOGRAB_DOUYIN` → 空。空是合法状态：
没配时下载以一句可读原因失败、服务层接着回退，路由默认表不因此偷偷改（spec 明写抖音默认
douyin-downloader 不得在实现里改回）。**可见的编辑与检测入口归票 07 的状态卡**，与票 02 把
yt-dlp 路径的编辑入口留给票 07 是同一个处理；本票不在工具条上加第二个只读路径格。

### 2026-10-27 — 上游两个坑，适配器照着绕

- **退出码不可信**：上游单条失败时只打印失败、进程仍以 0 退出。所以成败一律看临时区里有没有
  出现产物（递归扫、只认视频扩展名、附件开关在生成的配置里全关）。`blockedLinkFailsEvenThoughTheExitCodeIsZero`
  用一个照真上游演的假 run.py 盯着这条。
- **中文 stdout 的代码页**：Python 在 Windows 上把 stdout 重定向进管道时按本地代码页编码
  （简中是 GBK），我们按 UTF-8 读就是乱码，风控特征串一个也匹配不上，每次风控命中都会掉进
  兜底话里。适配器给子进程设 `PYTHONUTF8=1`（顺带让上游按 UTF-8 读我们写的配置）。这条是
  测试先红、后修的真 bug。

失败原因的锚点（`FAIL_DETAIL_UNAVAILABLE` / `ArgusSecurityPlugin` / `LoginRequiredError`）
**摘自上游源码，不是录制的真实输出**——本机没装上游。装好之后要按它实际打印的文字校准
`douyinoutput.cpp` 那张表；不一致就是上游变更的信号（spec 的 fixture 策略）。

### 2026-10-27 — 已知缺口：douyin 的「无水印」是承诺不是逐件核实

上游一律先挑 watermark=0 的地址，无水印是默认行为不是开关，所以 `provenanceFor` 恒报 true。
但全部无水印地址都取不到时上游会退回带水印候选，而我们不看它究竟退没退——那种情况下徽章会说
「无水印」而文件其实带水印。要如实反映得读上游落下的作品 JSON，v0.1 不做；缺口写在
`DouyinAdapter::provenanceFor` 的注释里，别当成已经解决了。

### 2026-10-27 — 路由表的持久化与编辑 UI 归票 07

本票的接缝是 `ApplicationService::setRouteDefault()`：改完立刻生效，已经解析出来的条目列表
也按新表重算候选（`routeDefaultChangeAppliesToTheNextPaste` 盯着）。不读一个还没有人写的
设置键——票 01 的 review 删过同一种「没有调用方的读取」。

### 2026-10-27 — 基础层 Menu / MenuItem 由本票首建

ui.md 基础层清单里 `Menu` 一直挂着没有归属票；覆盖下拉需要就地弹出的一层（ComboBox 是 32px
高、200px 宽的边框盒子，塞不进 64px 的行），所以本票建了它，`MenuItem` 作为它的内部件
（与 TabButton 之于 TabBar 同例），两处都回写进 ui.md。样张与视觉断言按票 10 立的规矩补齐：
`menuitem` 六格、`menu-popup` 整窗、票 04 控件列。

### 2026-10-28 — 实现完成

**落地的东西**

- `core/platform`：URL → 平台名，照抄 yt-dlp 的 extractor 叫法（youtube / douyin / twitter），
  与条目上的 platform、库文件名的 `[平台]` 同一套名字——同一条内容经两个后端进来时去重键才对得上。
- `core/router`：「平台 → 默认后端」的可配置路由表，内置默认只有抖音 → douyin-downloader
  （用户政策）；表外平台走通用后端。
- `core/backendadapter`：加 `resolveFailed` / `downloadFailed` 两个事件（原因由适配器翻译成
  两句封顶的用户话，ui.md 文案格式）、`canResolve()`、`provenanceFor(platform)`。
  后者是「这个后端在这个平台上下到的东西出处会是什么」，适配器上报出处与界面下载前预告
  共用同一个答案，不会跑偏。
- `core/applicationservice`：路由顺序（表选定的在前）、解析与下载两条路上的自动回退
  （专用 → 通用，穷尽后才把失败报给界面）、`RoutedEntry`（条目 + 能走哪些后端 + 各自的出处预告）、
  覆盖参数、`resolveFailureReason()`。回退是既成事实不是待办，界面上不单独标（ui.md 状态与反馈 1）。
- `core/ytdlpadapter`：放宽成通用后端（接任何 http/https），无水印改按平台判（抖音经它下到的带水印）；
  失败一律发事件并留 stderr 进日志。
- `core/douyinadapter` + `core/douyinoutput`：单链接驱动上游 CLI；每次生成一份 config.yml
  （不碰用户目录里的那份，cookie 一律不写）；认产物靠扫临时区；失败原因按锚点翻译。
- `app/entrylistmodel`：行上多记 routes / 选中的下标 / 失败原因；`downloadState` 加 `failed` 态
  （票 02 留下的「失败行永远停在下载中」就此补上）；`backendChoices` / `backendChoiceIndex` /
  `failureReason` 三个角色；`setBackendChoice()` / `backendChoiceAt()`。
- `app/appsession`：注册 douyin 适配器（没配目录也注册——不注册等于把用户政策悄悄废掉）、
  接 `downloadFailed` 到模型、解析失败的内联提示改用适配器翻译过的那一句。
- `ui/`：基础层新增 `Menu` / `MenuItem`（内部件）；`ProvenanceBadge` 未入库时可点、就地展开
  覆盖下拉；`EntryRow` 加失败态（danger.muted 底、第三行内联原因、按钮换「重试」）。

**刻意留给后续票的缺口**

- **路由表的编辑 UI 与持久化归票 07**（见上）。
- **douyin 的档位翻译归票 06**：本票让上游用自己的默认 `video_quality`，不替它翻译语义档位。
- **解析失败那句提示分不清「要 cookie」和「内容不可见」**：yt-dlp 对抖音报的是
  "Fresh cookies are needed"，我们只翻译成「没能解析这条链接」。登录态指引归票 07 的状态卡，
  届时这句要换成指向修复入口的话。
- **真上游一次都没跑过**：本机没装 douyin-downloader，装了也会被风控挡（上游 README 自述）。
  适配器对真上游的行为只有源码级依据；第一次真跑就是校准 `douyinoutput.cpp` 那张表的时机。

**验收核对**

- 全量 ctest 绿：`tst_applicationservice` 30（新增 9：抖音默认走专用后端、表外平台走通用、
  下载失败回退且入库、解析失败回退不改下载路由、回退穷尽报最后一次原因、改路由表对新粘贴与
  已解析条目都生效、认不出的平台键被拒、覆盖到通用、覆盖回专用）、`tst_douyinadapter` 15（新增：
  配置内容 / Windows 路径 / 附件开关与不编 cookie / 命令行 / 三条失败原因翻译 / accepts /
  canResolve 但必须收尾 / 出处恒无水印 / 没配目录不起进程 / 递归认产物且不认附件 /
  退出码 0 也算失败）、`tst_entrylist` 36（新增 11：预告、换选、越界、单候选、库条目无候选、
  候选变少夹下标、失败态、库条目忽略失败、重试清原因、换选清原因、隐藏行记失败）、
  `tst_ytdlpadapter` 9、`tst_visualfoundation` 15（新增 Menu 底与 MenuItem 两条）、
  `gallery_preview`（样张补 menuitem 六格、menu-popup、票 04 控件列，浅深各三张），零 skip。
- 真窗口人工验收（computer-use 驱动）：本机 yt-dlp 解析抖音要 cookie，所以用 `build/douyin-acceptance/`
  里一次性的假 yt-dlp（只演 dump-json 与写产物，不入库）加 `tests/fixtures/douyin-upstream/run.py`
  这个照真上游形态演的假上游（单条失败退出码仍 0、产物套层级落盘）把纵切跑通：粘抖音链接出行、
  徽章「douyin-downloader ▾ 无水印」；点徽章就地展开下拉、勾在当前默认上；换选 yt-dlp 后徽章变
  「yt-dlp ▾ 带水印」；换回 douyin 点下载，产物入库、徽章变不带箭头的既成事实、sidecar 记
  `douyin-downloader / watermarkFree: true`；换一条被假上游判成风控命中的链接，回退到通用后端入库、
  徽章如实变「yt-dlp 带水印」、全程没有「已回退」字样；再换一条两个后端都失败的链接，行落在失败态
  （danger.muted 底、第三行内联原因、按钮变「重试」），不再停在下载中；库条目那一格始终不带箭头。
  换真 yt-dlp 再起一次，粘抖音链接验证解析失败的内联提示（两句、danger 色、不贴 stderr）。
  两次会话 stderr 零 QML 报错。验收产生的两条假库条目已用界面自己的删除清掉，Rick Astley 那条原样保留。

### 2026-10-29 — 真上游实测：单条链接是平台挡的，主页链接靠浏览器兜底能成

装上真上游后（用户自备 clone + venv，cookie 已于 2026-10-29 登录）用当前可播作品跑了两轮：

- **单条视频** `https://www.douyin.com/video/7695755381297709160`：上游请求
  `aweme/v1/web/aweme/detail/` 直接 403，响应体是 `Blocked by ArgusSecurityPlugin Uifid Not Found`。
  不是退出码那个坑，是平台拒绝；换当前新作品、换 cookie 都一样。
- **yt-dlp 同一条也 403**，把上游的 `config/cookies.json` 转成 Netscape 喂 `--cookies` 依然 403
  （它的抖音 extractor 请求不带签名，源码里留着 verification challenge 的 TODO）。所以票 07
  Comments 记的「cookies.json 转 Netscape 喂 yt-dlp 是抖音纵切的真修法」**实测无效**。
- **博主主页** `https://www.douyin.com/user/<sec_uid>`：内层 API 同样 403，但上游自动退回
  Playwright 真浏览器（同步 47 个浏览器签出的 cookie）后 18/18 条全部下载成功。

结论：抖音的成败按**链接形状**分，不按后端分。上面「解析一律让给通用后端」的设计正好反了——
yt-dlp 对抖音任何形状都不成，而主页恰恰是通用后端必败、专用后端能成的形状。2026-10-29 用户
决定：**先做完已规划的 05/06/08/09，再单开一张票改抖音形状**（主页直投专用后端、跳过 yt-dlp
解析；单条如实报平台拦截）。本票的解析委派、`canResolve()` 的语义与 `ytdlpoutput` 里那句
登录提示都留给那张未来票一并重写，别在本票或 05/06/08 里顺手改。
