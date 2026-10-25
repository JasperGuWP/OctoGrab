# 02 — YouTube 单链接闭环

**What to build:** 第一个真后端纵切：粘贴 YouTube 链接 → 路由到 yt-dlp 适配器 → 子进程解析出条目（标题、时长、大小、分辨率）→ 选档位（本票只做 yt-dlp 的参数翻译）→ 下载并显示进度 → 产物从临时区移入库目录、按统一模板命名并写 sidecar → 媒体库列表可见且带出处。yt-dlp 可执行文件位置本票由设置项手动指定。

**Blocked by:** 01 — 工程骨架与主接缝测试 harness, 10 — 视觉地基

**Status:** done

- [x] 粘贴 YouTube 链接后条目列表出现真实元数据
- [x] 下载过程有进度反馈，完成后文件位于库目录且命名符合统一模板
- [x] 媒体库中该条目的出处显示为 yt-dlp
- [x] sidecar 与媒体文件同主名存在，含平台、内容 ID、标题、出处等字段
- [x] 适配器接缝测试：用录制的 yt-dlp JSON fixture 断言解析结果
- [x] 主接缝测试：假适配器路径下入库与命名行为正确

前三条未勾不是因为没做，是因为它们的判据在界面上，而界面被票 10 挡着——见下面「2026-10-25 — 核心半程实现完成」。核心侧对应的部分（真实元数据解析、进度事件到达主接缝、出处记为 yt-dlp、文件落进库目录且命名符合模板）都已实现并有测试或真后端冒烟记录。

## Comments

### 2026-10-25 — 范围决定：本轮只交付核心与测试

本票声明被票 10（视觉地基）阻塞，而票 10 尚未实现（仓库里只有 `docs/design/ui.md` 契约与 ADR-0006/0007，没有 `Theme` 单例、没有 `OctoGrab.UI` 模块）。与用户确认后按票 10 自己的判断切开：

> 它是纯 QML 与资源工作，与 yt-dlp 子进程驱动、解析、入库命名互不依赖，也不共享任何测试接缝。

所以本轮交付适配器、解析、档位翻译、进度事件、入库命名与 sidecar 以及两个测试接缝；第一屏 QML（粘贴入口、条目列表、`EntryRow` / `Thumbnail` / `ProvenanceBadge`）等票 10 落地后再补，届时勾掉前三条验收项。本票保持 `ready-for-agent`，剩余部分仍被票 10 阻塞。

### 2026-10-25 — 核心半程实现完成

**落地的东西**

- `tests/fixtures/ytdlp/`：真实录制的 fixture。`record.py` 是唯一的录制入口，把命令与裁剪规则写死在里面，测试红时可一条命令重录。
  - `youtube-watch-dump-json.json`：`--dump-json` 的真实输出，57KB 单行（一行一个 JSON 对象，与上游同形——排版成多行会让测试走的不是生产路径）。
  - `download-progress.log`：真下一次 `-f 160+139` 录的 37 行日志，含 yt-dlp 自己打的噪音行、两段 `downloading|`、两段 `finished|`、`[Merger]` 与删除中间文件的行。
  - 裁掉的是 `automatic_captions`（504KB）、`subtitles`、`heatmap`，以及 `formats[]` / `requested_formats[]` 里的 `url` / `manifest_url`。理由：这些字段没有一处被解析，而格式 URL 带时效签名，每次重录都整片变动，留着 fixture 的差异就没法读。裁掉的字段不再构成上游变更的报警——被解析的字段仍然构成。
- `core/tier.h`：`MediaType`（视频 / 音频）、`QualityTier`（原始 / 最高可用 / 2160 / 1080 / 720）、`TierSelection`。画质档的名字直接写分辨率数字而不是 4K / Full HD：翻译时要拿去和后端的高度上限比。
- `core/mediaentry.h`：条目补上 `author`、`mediaType`、`durationSeconds`、`sizeBytes`、`resolutionHeight`、`uploadDate`。元数据一律 `std::optional`——后端没报就是没有，不填零值，界面按 `ui.md`「缺字段整段省略」处理。
- `core/ytdlpoutput.h/.cpp`：适配器接缝的可测面，全是纯函数（不起子进程、不碰文件系统）。
  - `parseDumpJson`：一行一个 JSON 对象 → 条目列表；解析不出的行跳过。`filesize` 缺失时取 `filesize_approx`；`vcodec` 缺失或为 `none` 即纯音频；`total_bytes` 为 `NA` 时取 `total_bytes_estimate`。
  - `parseProgressLine`：进度行 → 进度事件。只认 `status == downloading`；`finished` 在多格式合并时会中途出现（视频段下完一次、音频段下完一次），当成完成会让进度条提前跳到 100%。
  - `resolveArguments` / `downloadArguments`：后端参数构造，档位翻译在 `formatSelector` 里。
- `core/ytdlpadapter.h/.cpp`：`YtDlpAdapter`，QProcess 编排。`accepts()` 认 YouTube 主机（按后缀比较，`notyoutube.com` 不会被认进来）。
- `core/backendadapter.h`：新增 `downloadProgressed` 事件（票 01 显式留给本票）；`download` 增加 `TierSelection` 参数；`resolved` 增加请求 URL 参数（票 01 也点了这一条：真实异步子进程需要关联标识，迟到的解析结果不能覆盖更新的一次请求）。
- `core/medialibrary.cpp`：`MediaLibrary::ingest` 是票 01 指明的唯一改动点，现在做统一命名、撞名顺延、跨卷移动、写 sidecar。
- `core/applicationservice.cpp`：进度事件信号到信号直连转发；按请求 URL 丢弃过期解析结果。

**命名模板**（与用户确认过）

`[平台] 作者 - 标题 [内容ID].ext`，撞名顺延 ` (2)` / ` (3)`。作者缺失时连同 ` - ` 整段省略（`ui.md`：分隔符只在两侧都有值时存在）。

- Windows 非法字符（`<>:"/\|?*` 与控制字符）换成空格再压缩空白——换空格而不是删掉，否则「标题: 副标题」会粘成「标题副标题」；末尾的点与空格一并去掉，Windows 会静默吃掉它们，留着就和 sidecar 的主名对不上。
- 保留设备名（CON / NUL / COM1 …）不需要特判：主名一定以 `[平台]` 开头，不可能正好等于其中任何一个。
- 长度上限：标题 80、作者 40、主名 150。平台与内容 ID 是去重键的两半，任何情况下不截，超出的部分只从标题上砍。撞名后缀是截断之后才接上去的，所以预算里要为它预留位置，否则第二个版本会被顶出 150。
- 与 `spec.md`「含平台、作者、日期、标题等要素」的偏离：**不放日期**（用户选定的模板里没有）。`uploadDate` 仍然解析并存进 sidecar，票 03 要按时间排序时数据是在的。

**sidecar**

与媒体文件同主名的 `.json`，`QSaveFile` 原子写。字段：`platform`、`contentId`、`title`、`sourceUrl`、`mediaType`、`fileName`，以及存在时才写的 `author`、`durationSeconds`、`sizeBytes`、`resolutionHeight`、`uploadDate`，加一个 `provenance` 对象（`backend` 用上游项目名而不是枚举下标，`watermarkFree`）。缺的字段整段省略、不写 null——读回来时「没有这个键」就是「后端没报」，与票 03「缺少 sidecar 的文件不做猜测」同源。`fileName` 必须存：sidecar 与媒体文件同主名但不同扩展名，光看 sidecar 自己推不出媒体文件叫什么。写 sidecar 失败会把已移入的媒体文件删掉再返回失败，库里不留索引不到的孤儿。

**验收核对（核心侧）**

- 全量 ctest 绿：`tst_applicationservice` 13 条、`tst_ytdlpadapter` 9 条，零 error 零 warning。
- 适配器接缝用录制的真实 fixture 断言解析结果与档位翻译，测试不联网。
- 主接缝在假适配器路径下断言入库、命名、撞名顺延、sidecar 字段、进度到达、档位递到适配器、过期解析结果被丢弃。
- **真后端端到端冒烟跑过一次**（临时测试目标，跑完删掉，不进仓库也不进 ctest——它要联网）。yt-dlp 2026.10.21，`https://www.youtube.com/watch?v=dQw4w9WgXcQ`，档位 720p：解析出真实标题 / 作者 / 时长 213s / 高度 2160 / 上传日期 2009-10-25；39 条进度事件；yt-dlp 选中 `398+251` 合并成 21MB `.webm`；产物按模板落进库目录、sidecar 同主名生成、临时区清空。复现方式：`OCTOGRAB_YTDLP` 指向 yt-dlp，跑一个把 `YtDlpAdapter` 接进 `ApplicationService` 的 QTest，用 `QTRY_VERIFY_WITH_TIMEOUT` 等异步完成。
- **冒烟顺带暴露的一个命名观感问题，记下来但没动**：真实 YouTube 标题常常自己就带了频道名，这条视频解析出 `title = "Rick Astley - Never Gonna Give You Up (Official Video) (4K Remaster)"`、`uploader = "Rick Astley"`，于是入库名是 `[youtube] Rick Astley - Rick Astley - Never Gonna Give You Up (Official Video) (4K Remaster) [dQw4w9WgXcQ].webm`——作者出现两次。这是选定模板与真实数据的正常相遇，不是 bug：模板不知道标题里已经含了作者，去猜（比如发现标题以作者名开头就删掉）会在作者名与频道名不一致时切错。要不要处理、怎么处理，等票 03 把库列表做出来、能一眼看到几十条真实名字时再定。

**刻意留给后续票的缺口**

- **yt-dlp 可执行文件位置只是 `YtDlpAdapter` 的构造参数，没有设置项与持久化。** 票面写「本票由设置项手动指定」，但设置项要有地方填——那是设置页，属票 07（`ui.md` 把「yt-dlp 路径」列在设置页里）。现在加一个没有调用方的 `Settings` 类型就是票 01 code review 删掉过的那种东西。接线随第一屏一起做。
- **合并多格式需要 ffmpeg 在 PATH 上。** 本机有（`E:\Application\ffmpeg`），所以冒烟能跑。720p 以上的 YouTube 视频没有单文件格式，`bestvideo+bestaudio` 必然触发合并。**票 09（Windows 打包）必须决定 ffmpeg 怎么随应用分发**，否则用户装了 OctoGrab 却下不到 1080p。本票不打包、不指定 `--ffmpeg-location`。
- **多格式下载的进度是分段报的。** yt-dlp 的 `downloaded_bytes` / `total_bytes` 是「当前这一段格式」的，所以合并下载时进度条会先走完视频段再从头走音频段。适配器照原样上报，不估算、不累加（`ui.md`：进度数值不做补间，后端推多快就显多快）。真要合成一条总进度得知道所有段的总大小，那是格式选择的地盘，归票 06。
- **合并后的容器由 yt-dlp 决定，没有强制。** 冒烟那次是 `.webm`（视频 vp9/av1 + 音频 opus）。不传 `--merge-output-format`：「原始」档不应该偷偷换容器。要是产品上决定库里一律 mp4，那是票 06 的档位语义决定，不是这里加个参数。
- **`Original` 与 `BestAvailable` 在 yt-dlp 上同值**，都翻译成它自己的默认选择器 `bestvideo*+bestaudio/best`。区别只在别的后端上成立：票 06 的验收项「douyin 的『原始』档翻译为其 original 语义」说的就是这个。现在硬造一个区别是假的。
- **音频档不看画质档**，一律 `bestaudio/best`。哪一档该灰掉、为什么灰，是票 06 的动态可用性。
- **`Provenance.watermarkFree` 在 `YtDlpAdapter` 里是常量 `true`。** 这只在 `accepts()` 仅认 YouTube 时成立。源码里已就地标注：票 04 把它放宽成覆盖上千个平台的通用后端时，这里必须改成按平台判断——同一个 yt-dlp 下到的抖音内容是带水印的。
- **失败路径全是静默返回**（进程起不来、非零退出、结果文件缺失）。与票 01 的处理一致：可读的失败原因与一键重试属票 04。进程起不来至少 `qWarning` 一条，否则人工验收只看得见「什么都没发生」。
- **一次只允许一个解析在飞**没有显式守卫，靠 `resolved` 回带的请求 URL 丢弃过期结果。够单链接用；票 05 批量下载多条时若允许多个下载并发，`<内容ID>.octograb-result` 这个结果文件名会撞——届时要么按下载编号分子目录，要么换关联标识。
- **`platform` + `contentId` 的 Data Clump 又长了一处**（`DownloadProgress`，此前 `MediaEntry` 与 `DownloadOutcome` 已有）。票 01 的 code review 把 `EntryKey` 判给票 05，这里维持不动。
- **`CONTEXT.md` 缺 `sidecar` 词条。** `spec.md` 通篇在用，代码也依赖这个概念，但 glossary 里没有。按 `docs/agents/domain.md` 的约定记在这里交给 `/domain-modeling`，不自行添加。
- **票 06 的第一条验收项已被本票覆盖**（「选择 1080p 时 yt-dlp 适配器收到的参数确为 1080p 上限」由 `tierSelectionTranslatesToFormatArguments` 断言）。票面记账上的重叠，不是抢工——翻译在本票，可用性与灰态在票 06。

**yt-dlp 侧踩到的两个坑（记下来省得下次重踩）**

- `--print` 会把进度输出整个吞掉，只剩 print 模板那一行进 stdout。要同时拿进度和最终产物路径，只能用 `--print-to-file`：进度留在 stdout，路径单独落一个文件。合并多格式时产物名与扩展名都由 yt-dlp 决定，靠扫临时区猜不可靠，这个文件是唯一的权威来源。
- `--progress-template` 的类型前缀是 `download` / `postprocess`（见 `options.py` 的 `allowed_keys`），**不是 `postprocessor`**。写错时 yt-dlp 不报错，而是把整个字符串当成无类型模板套到 download 上，于是所有进度行都变成那个模板渲染出来的东西（`%(postprocessor.status)s` 在 download 上下文里是 `NA`）。同一个选项传两次时后者会覆盖前者。
- `-f worst` 在 YouTube 上会选中 storyboard（`sb0`–`sb3`，mhtml），录小样本时得指名格式。

### 2026-10-25 — code review 结论

按 `/code-review` 的双轴走了一遍（Standards 轴 + Spec 轴，固定点 `5a7a90f`，工作树未提交）。

- **Standards 轴**：两条硬违规，均已改。① `backendIdForName()` 定义了但零调用方——它唯一的消费者是票 03 的 sidecar 读回，票 01 的 review 删掉过同一种东西，已删除并在头文件注明等票 03 再加。② `CONTEXT.md` 的 `_Avoid_` 同义词在注释里泄漏了三处（「兜底」「来源 URL」「重跑」「站点」），已改写；`medialibrary.h` 与 `mediaentry.h` 里的「输出目录」「已下载」是 `spec.md` 原话与字面动词，保留。判断类的四条里改了两条：`resolve` 与 `download` 里重复的 QProcess 起手式抽成 `prepareProcess()`（不 `start()`，因为 `FailedToStart` 可能同步发出，先启动后连接会漏）加一个 `succeeded()` 谓词；进度转发从 lambda 改成信号到信号直连。
- **Spec 轴**：一条真 bug，已修。撞名后缀 ` (2)` 是在截断**之后**接上去的，150 字符的主名会变成 154，突破用户确认过的上限；`libraryBaseName` 增加 `reservedLength` 预留位，并把截断测试扩成「同内容入库两次、两个主名都 ≤150」。另有两条记为缺口而非改动：yt-dlp 路径的设置项（见上，随第一屏一起做）、`YtDlpAdapter` 的 QProcess 编排没有自动化覆盖（`tst_ytdlpadapter` 这个名字对着票面「适配器接缝测试」，测的是接缝上的纯函数；进程编排靠上面那次真后端冒烟，本票不引入联网测试）。
- **据此没有改的**：`Original` 与 `BestAvailable` 在 yt-dlp 上同值（硬造区别是假的，理由见上）；`platform` + `contentId` 的 Data Clump（票 05 的地盘）；`record.py` 对录制内容的裁剪（用户已确认，理由写在脚本里）；`tst_ytdlpadapter` 的名字（对应票面措辞）。

### 2026-10-25 — 第一屏落地，三条验收项勾掉

票 10 完成后接续本票剩下的那一半：第一屏 QML、把 `ApplicationService` 与 `YtDlpAdapter` 接进 `src/app`、yt-dlp 路径的接线。双轴 code-review 固定点 `e0d065e`，工作树未提交。

**落地的东西**

- `src/app/` 是 QML 面前那一层，三个文件，只有 `AppSession` 带 `QML_ELEMENT`（全项目唯一链接 Qml 的类型；core 与模型都只依赖 QtCore，所以模型能在无 GUI 的测试里跑）。
  - `appsession`：设置取值 = QSettings 键 `backend/ytdlp/executablePath` → `OCTOGRAB_YTDLP` → PATH 上的 yt-dlp（与用户确认过：本票不做选择器也不做设置页，07 的设置页是唯一编辑入口）。工具条右端把 yt-dlp 路径与保存位置一起只读显示；yt-dlp 找不到时那一格换成 severe 色内联提示、解析按钮同时禁用。库目录默认 `<视频>/OctoGrab`，**不读** `library/directory` 这个还没有人写的键——票 01 的 review 删过同一种「没有调用方的读取」，自定义入口随票 07 一起加。
  - `entrylistmodel`：通栏列表的行集合 = 解析结果 ∪ 库条目（ui.md 屏幕骨架 4：不存在第二个常驻列表），键为平台 + 内容 ID，顺序按首次出现、之后不乱跳。显示字符串（`3:33` / `232 MB` / `2160p` / `1.0 KB/s`）在这一层排好，QML 只摆不排；缺字段给空串，界面按「整段省略」处理。`downloadState` 三态用字符串跨边界（`pending` / `downloading` / `library`）：跨到 QML 那边枚举要注册类型，字符串不用。
  - `tierchoices`：档位显示名（spec 故事 11 的顺序：原始 / 最高可用 / 4K / 1080p / 720p）与「下标 → 核心枚举」出自同一张 constexpr 表，两边不可能跑偏；「4K」对着 `Resolution2160` 这一行配对写死。默认下标由 `TierSelection` 的默认值反查，不另写一份常量。
- `src/ui/` 首建票 02 归属的三个领域组件：`EntryRow` / `Thumbnail` / `ProvenanceBadge`。Thumbnail 的圆角走 `MultiEffect` 的 `maskEnabled` + `maskSource`（同机实测画得出来——坏的是阴影不是 MultiEffect，已回写 ui.md 阴影一节）；元数据数值列固定列位、列内右对齐（ui.md 屏幕骨架 5 的超宽屏扫读），列自带边界所以这一行不用「·」；`actions` 槽位留给票 03，真挂了一个按钮验过能挂。
- `Main.qml`：粘贴入口（常驻输入框、回车即解析、`Ctrl+V` 聚焦、按钮内联 loading）、工具条（类型 / 档位 / 保存位置 + yt-dlp 只读）、通栏列表、解析中 4 行骨架加一行「正在解析…」、内联提示（没有后端能处理 / 没解析出条目）。根用 QtQuick 的 `Window` 而不是 `ApplicationWindow`：那样就不必 import QtQuick.Controls，免得和 OctoGrab.UI 的同名控件撞出二义性（契约不做菜单栏，ApplicationWindow 没有非用不可的东西）。
- 核心侧补三处：`MediaEntry.thumbnailUrl`（解析 + sidecar 各一行，缺了票 03 重建不出条目行的图）；`ApplicationService` 的 `isResolving()` 与两个变更通知（QML 绑不上 const 引用；「在飞」只能由服务层给——同步的假适配器会把「调用前设真、事件里设假」的推断卡死在真上）；`YtDlpAdapter` 解析失败也发 `resolved(空)` 收尾，否则界面永远停在骨架行（失败原因仍属票 04，空结果不是原因）。
- **Qt 6.8 的 msvc 构建不带 WebP 图像插件**（`plugins/imageformats` 只有 gif / ico / jpeg / svg），而 YouTube 首选 thumbnail 是 `.webp`：照原样上报缩略图就永远停在占位骨架上（真窗口上抓到的）。解析器改为按上游的 `preference` 从高往低挑 jpeg / png 变体；白名单是写死的而不是运行时查 `QImageReader`——服务层只链 QtCore 问不了，且 jpeg 在任何机器上都解得开，存进 sidecar 换机器也不瞎。

**修了票 10 的一个 bug**

`Button.qml` 的 background 接的是 `fillRest` 而不是算好的 `fill`，禁用的主按钮画得和静置一模一样（第一屏的解析按钮在 yt-dlp 缺失时该灰却没灰）。改成 `fill`；`tst_visualfoundation` 补两条断言盯背景与边框的**实际接线**——原来只验算出来的属性，正好放过这个错，是「绿了但没验到」的现成例子。

**验收核对**

- 全量 ctest 绿：`tst_applicationservice` 15、`tst_ytdlpadapter` 9、`tst_entrylist` 14（新增，无 GUI）、`tst_visualfoundation` 13、`gallery_preview`，零 skip。
- 三条人工验收在真窗口全过（yt-dlp 2026.10.21，`dQw4w9WgXcQ`，720p）：条目行出真实标题 / 作者 / 232 MB / 2160p / 缩略图与 3:33 角标；下载中动作区换成 `1.9 MB/s`、缩略图下沿出进度条；完成后库目录里是模板名 `.webm` 加同主名 sidecar（含 `thumbnailUrl`），行上出处徽章 yt-dlp + 无水印。浅深两套都出图看过，深色 token 逐点量过像素。
- 旁路两条也看过图：粘 douyin 链接在粘贴框下出 danger 色「没有后端能处理这条链接…」且已有行不被清掉；`OCTOGRAB_YTDLP` 指向不存在的路径时工具条出 severe 色提示、解析按钮禁用。

**刻意留给后续票的缺口（本轮新增）**

- **下载失败时行停在「下载中」**：失败事件、可读原因与一键重试属票 04。解析失败本轮收了尾（空 `resolved`），下载失败没收——要收就得先定失败态的形状，那是票 04 的地盘；日志里有三条 qWarning 当线索。
- **空列表什么都不画**：`EmptyState` 归票 03（组件归属规则），不提前建。
- **行上没有勾选框**，连左侧 24px 占位也没留：票 05 连占位一起加。现在预留会在第一屏左边留一条说不清的空白。
- **`entryKey()` 是模型私有的拼键函数**（第四处 platform + contentId 拼接）：票 05 的 `EntryKey` 落地时把它收进去，本票不先建类型。
- **作者出现两次的命名观感问题**（上一轮记的）现在在真界面上能看见了，仍等票 03 把库列表做出来一起定。
- **领域组件里的字体八行样板**与票 10 的基础控件同款重复。收成一个共享内部件要回头改票 10 的六个控件，属静默重构，不做；`Main.qml` 用的是文件内联 component，不进 OctoGrab.UI。

**ui.md 回写**：条目行基准值校准完成（64px 行高 / 96×54 缩略图维持原值，理由写进「条目行的密度」）；「待实测」一节清空；阴影一节补一句 `maskEnabled` 实测可用。

