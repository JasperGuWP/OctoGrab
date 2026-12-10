# OctoGrab

兼容多个上游后端的视频聚合下载工具：只适配、不修改上游，把 yt-dlp、douyin-downloader、wx_channels_download、dtk 统一到同一个桌面界面与媒体库。

## 现状

**v0.1 已全部收口**：票 01–08、10、11、13–22 done，12 置 `wontfix`，09（Windows 打包）2026-11-10 实机人工验收通过置 done。发布包两边都有证据：本会话自动验的是「zip 解压到仓库外、PATH 去掉 Qt 后那份副本仍能起来」（「解压到哪都行」这半句第一次有证据）、内嵌 manifest 为 `asInvoker`、Qt 与 app-local MSVC 运行时齐全且无 debug 泄漏、ctest 12/12；干净机器双击、真微信客户端起代理、五个闭环三项由用户报告通过（记录方式是用户报告、非会话实测）。其中「抖音批量」一环由票 17 退休（2026-11-10 落地：主页链接经直投第一次真能跑通闭环，活抖音后端 + 真账号的人工验收已通过，见其落地记），走查清单第 4、5 步已就地更正成直投后的新形状。票 13（供给双链路互备，ADR-0008）不在 v0.1 原范围，是后补的韧性票：探测定首选域名、原生与 gh-proxy 镜像运行时互为备份。票 14–16（2026-11-09 grilling 定案）同样不在 v0.1 原范围，是后补的交互票：操作条加反选、解析完滚到新批次首行并把批次大小说出来、单条链接一步下载（ADR-0009，弹窗承载解析结果在那里被否）；三张均已落地，票 16 的活抖音出处徽章、抖音覆盖逃生门与自动下载失败态三样人工验收已由用户 2026-11-10 报告通过（记录方式是用户报告、非会话实测，见其落地记）。票 17（抖音直投，ADR-0010，2026-11-09 grilling 定案）同样不在 v0.1 原范围，是后补的路由票：抖音链接跳过解析、直投 douyin-downloader（URL-only 行作载体、主页链接走浏览器兜底且全量产物入库、单条链接如实报平台拦截、不跑自动回退），已落地并收口：作者主页链接的真上游闭环 2026-11-10 实测成立（直投配置补 `auto_cookie: true` 后浏览器兜底补到 54 条、逐条入库），真门禁下的话术按那次真跑校准三句；两个已知缺口（headless 不可配、长 run 无取消）按票面不建。票 18（解析窗，ADR-0011，2026-11-11 grilling 定案）同样不在 v0.1 原范围，是后补的交互重设计票：合集解析结果搬进独立非模态窗口（批次只住窗口、关即藏、入队移回主列表、单条自动下载与抖音直投不开窗），票 15 的滚动退役、SelectionBar 移进窗口；2026-11-11 落地并收口：真窗口浅深两主题验收全案过（含关即藏芯片三档、入队移回主列表、单条与直投不开窗、带窗关主窗自然退出），实现期揪出退出僵尸真凶是解析窗 `close.accepted = false` 拒掉退出流程的 closeAllWindows（改接受关闭，关即藏语义不变），主列表改分区排序（非库行在库行前）；单条+自动下载按用户定案改「芯片报解析、结果才开窗」（ADR-0011 措辞随校准）；Ctrl+F 因自动化工具投递不了 Ctrl 和弦未机器验、已记落地记。票 19（保存位置可点，2026-11-11 grilling 五问定案）同样后补：主窗与解析窗工具条「保存位置」变下拉菜单（与类型/档位同款标准底盒子 + 常驻箭头 + 就地菜单「换目录… / 打开库目录」，同一个 FolderDialog、同一份全局状态、「文件没跟着搬」notice 按入口路由；用户四次验收反馈后由可点路径改下拉再改标准底盒子、弹层再照 ComboBox 弹层契约对齐（铺满盒子宽、默认高亮、贴不下翻转）），基础层 ToolTip 同票首建，ADR-0011 只读条款随修订；真窗口浅深两主题验收全案过，Enter 缺陷由验收抓到并修（AbstractButton 只认空格不认回车，组件补 Keys 处理），注册表终态与验证前快照逐字一致。票 20（首帧兜底缩略图，ADR-0012，2026-11-12 grilling 七问定案）同样后补：后端没报缩略图的库条目用托管 ffmpeg 抽字面第 0 帧、宽 320px 等比 JPEG，同主名第三件住库目录、靠命名约定发现、sidecar 零改动、删除三件一起删；入库时抽 + 启动补齐（串行队列、30s 超时、失败静默、ffmpeg 缺失整体缺席不触发供给），显示远端优先本地兜底；2026-11-12 落地并收口：真窗口浅深两主题全案过（启动补齐、微信临时区产物入库时抽帧、三件删、缺 ffmpeg 骨架无 notice、下次启动自愈），析构途中再起进程的缺陷由 code-review 抓到并修。票 21（解析时下载封面，ADR-0013，2026-11-12 grilling 八问定案）同样后补：带远端封面的 yt-dlp 解析条目（音视频都算）在解析结果到达时异步抓封面、解码缩 320px JPEG 住应用缓存 covers/（启动整清），入库转正成同主名 jpg（复用票 20 第三件契约、sidecar 零改动）；显示翻转本地优先远端兜底，首帧判据改「库里缺本地图」、封面优先首帧补缺，迟到封面与重解析覆盖旧首帧，失败静默不重试、无开关；微信/抖音直投不动；code-review 抓到并修转正先 remove 后 copy 会丢旧图的缺陷（改先写 .tmp 再换）。票 22（下载后格式转换，ADR-0014，2026-11-12 grilling 十问定案）同样后补：工具条「格式」标准底盒子 + 两级子菜单（封装 MP4/MKV × 编码 跟随源/H.264/H.265），默认保持原样、选了才转、收下时快照、持久化；产物入库前经独立串行转换队列（ffprobe 探源判不动/转封装/转码，30 分钟超时、失败保留原文件 + notice），行内等待转换/转换中 x%，三条后端路统一、音频不参与、解析窗镜像；2026-11-12 落地并收口：真窗口浅深两主题全案过（含灰掉盒真鼠标原因 tooltip、微信路夹具真转码闭环与失败路 notice），code-review 抓到并修六件（setFfmpegPath 摘账序、真队列自动化缺口补假 ffmpeg 进程测试、直投载体行镜像转换两态、探针认封装名与跳过封面流、remux 补百分比、灰掉改 interactive 否则 tooltip 收不到悬停）。票 23（dtk 作为可选抖音后端，ADR-0015，2026-11-17 grilling 十一问定案 + 用户实例 v5.1.11 实测）同样后补：`BackendId` 加 `Dtk`，路由表抖音行多出 dtk 候选、默认仍 douyin-downloader；选 dtk 时抖音翻回真解析（`/tools/parse-url` 认形状、短链 `/parse` 展开、单条 `/douyin/video`、主页 `/douyin/user/posts` cursor 翻整批、图文/直播过滤、中途页失败整败、`?wait=30` 上限、202 回落任务轮询），下载走服务端下载 + 文件取回（`POST /downloads` skip_existing → 轮询进度 → 取回视频核 sha256 进临时区，cover.jpeg 不取走 CoverFetcher 既有路），入库接缝一字不动、去重键 content_id=aweme_id 跨后端同键吸收；设置页第四张 dtk 卡（地址预填 + API key + 测试连接打 /system/status，QSettings 明文、不托管供给），档位质量阶梯与音频全灰（票 06 逐项机制）、不自动回退、逐条下载一条败不连坐；ADR-0010 修订为直投只在 douyin-downloader 路由成立。测试：tst_dtkadapter 43（loopback 假 dtk 服务真跑 QNAM→信封→轮询→取回 + 纯函数矩阵）、tst_applicationservice +8（路由分岔/直投零回归/同键吸收/不回退/全灰/不连坐）、tst_backendstatus +3 与三张卡契约随四张更新、视觉契约 +2 与列位对齐加 dtk 短名行、样张 +2/主题；全量 ctest 15/15 绿。真窗口浅深两主题验收本会话实测过（用户设置页填 key 后：测试连接无 key 真 401 话术/填 key 已连通+v5.1.11、路由三候选切换、短链真解析开窗带元数据与封面、解析窗档位全灰真鼠标、下载取回入库 sha256 与票面实测逐字一致、切回 douyin-downloader 直投零回归），注册表终态与快照逐字一致、夹具库隔离、key 验后清除不入仓库/记忆。v0.2 票 01（粘贴入口改一键按钮，2026-11-24 grilling 六问定案，`.scratch/v0.2/` 首票）同样后补：反转 ui.md 骨架 1 常驻输入框定案——工具条最左端 Primary「粘贴链接」读剪贴板、提取第一条 http(s) 链接（分享口令夹中文也认、多条取首、ASCII 句尾标点/闭引号修剪、scheme 大小写不敏感）走既有 resolveUrl，下不下载照「解析后自动下载」勾选框（挪到按钮旁）；notice 细行住工具条下方、Ctrl+V 直接触发（搜索框/设置页不抢）；服务层零改动；真窗口验收抓到工具条溢出与保存位置盒被饿成缝（两轮），定型收缩政策：类型/档位/格式三颗下拉统一固定宽 Theme.toolbarSelectWidth=88（2026-11-29 用户反馈三轮：票 01 定型的 110/130/140 三档先统一再收到最长标签零余量档，余量全给保存位置；格式盒面摘要只报封装不报编码（2026-11-30 用户反馈「格式菜单不需要显示详情」，最长摘要回到「保持原样」56、88 盒零余量装下，原「MP4 · H.265」ElideRight 省略问题随之消失；编码详情留在子菜单的勾里），菜单项全文靠弹层可读下限 Theme.selectPopupMinWidth=100 兜底——ComboBox 弹层与格式菜单取 max(盒宽, 下限)，保存位置弹层仍铺满盒子）、保存位置盒 fillWidth+可读下限 toolbarSelectMinWidth，随 ui.md 骨架 1 记；tst_pastedlink 7、样张 +2/主题，全量 ctest 16/16，注册表终态与快照逐字一致。v0.2 票 02（设置页改独立分类窗口，2026-12-01 grilling 十问定案）同样后补：反转 ui.md 骨架 6 整窗替换定案——设置搬进独立非模态窗口（照票 18 解析窗同一包语义：原生标题栏、任务栏独立一条、关即藏、开时居中于主窗、显隐与分类选中态住 AppSession），左栏五类（常规 + yt-dlp / 抖音 / 微信视频号 / dtk 各一类，yt-dlp 路径覆盖住 yt-dlp 类），右 pane 顶行分类大标题 + 跨分类常驻「检查后端更新」+ settingsNotice 细行；基础层首建 NavItem（竖向导航行，选中照 MenuItem checked treatment，不 checkable 防自翻断绑定）；主窗 settingsVisible / 推入动画 / 视差 / enabled 门禁全删、SettingsPage.qml 退役，齿轮与 Ctrl+, 幂等开 + 置前、设置窗内 Ctrl+, 藏窗、代理芯片深链改切「微信视频号」类（滚动定位退役）、Ctrl+V / Ctrl+F 不再因设置被禁；五类页常驻 visible 切换不用 Loader（保未提交输入与滚动位置），四张卡由 Instantiator 重parent 进各类页（Repeater 会对不同父的 delegate 报 stackAfter 警告）；840×600 / 最小 720×520，尺寸位置选中态不持久化（注册表零新增）；不做窗口级 Esc / 分类图标 / roving focus / 模态。NavItem 视觉契约先红后绿、样张 +2/主题（expected 44→46），AppSession 接线照票 18/01 先例由真窗口验收兜（AppSession 不编进 GUI-less 测试）；ui.md 骨架 6 重写 / 骨架 7 校准 / 组件表 +NavItem / 动效推入推出条款退役，不立新 ADR。v0.3（对齐 4K Video Downloader+ 的 UI 与功能面，总计划与四问定案住 `.scratch/v0.3/plan.md`，证据住同目录 research/ref）票 01（列表信息对齐）：帧率进数值列（MediaEntry.fps 整数帧、yt-dlp 解析四舍五入、0/缺失按没报、sidecar 键 fps、FpsTextRole、EntryRow 第三 MetricColumn 固定列宽 Theme.fpsColumnWidth=44 空值占位）；库条目缩略图中央播放叠层（住 Thumbnail、层序在时长角标之下，scrim 圆底 + E768，点击 = 行尾播放同一动作，非库行不画，常驻显形）；tab 行右端「N 条」计数（过滤后可见行数）+ 排序菜单（E8CB，默认/名称/上传日期，排序只作用库段、在飞段恒原序，非库行在前分区不变、日期新在前缺值段尾、会话内不持久化，AppSession.sortOrderIndex 照 categoryIndex 先例）；解析窗 delegate 镜像帧率列、不加排序。ui.md 条目行密度 / 骨架 15 / 组件表 / 图标清单随记。测试：tst_ytdlpadapter fps 矩阵、tst_entrylist 排序矩阵 +6、sidecar fps 往返、视觉契约列位三列 + 叠层显隐与点击、样张 +2/主题（expected 46→48），全量 ctest 16/16。v0.3 票 02（工具条内联文字式）：反转 88 统一固定宽盒子政策（2026-11-29 定案）对齐 4KVD+——灰标签 14px + 黑值 + 灰箭头、无盒底无边框、invisible 悬停底纹 + 焦点环照旧；ComboBox 加 inline 变体（设置窗保留盒子）、TierSelect/FormatSelect/SaveLocationPath 内联化、toolbarSelectWidth token 退役、弹层可读下限 100 与保存位置铺满组宽保留；保存位置箭头紧跟路径文本；FormatSelect/SaveLocationPath contentItem 改 Item 容器断 Row 隐式宽循环（撤背景隐式宽后摘要被饿成 0）；就地菜单开时收悬停提示（同 y 互盖盖住第一项）。真窗口浅深验收 + 900 宽溢出记既有缺口待独立票；注册表 IDENTICAL。v0.3 票 03（Smart Mode 开关）：反转「合集永远两步」（ADR-0009 修订段）——工具条「解析后自动下载」勾选框升级灯泡 Switch + 文字「智能模式」（基础层首建 Switch，开态绿轨道白拇指取 Primer button-primary 绿值、语义是「开」状态；灯泡 E82F 两族栅格化验字形），开 = 粘贴即按工具条预设直下（单条照旧、合集解析完去重后全入队不开窗、dtk 主页批同样），关 = 全部两步流、覆盖逃生门回来；关时参数下拉常驻不隐藏（不做模态参数窗）；core `isSingleVideoResolve` 退役换 `smartModeRequests`（已处理不领，统一批量勾选口径），`resolveOpensWindow` 全已处理/零条仍开；QSettings 旧键 `download/autoAfterResolve` 一次性迁移 `download/smartMode`。测试：服务层矩阵重写 + dtk 主页批真跑 103、视觉契约 test_switch_states + E82F 37、样张 +2/主题（expected 48→50），全量 ctest 16/16。真窗口验收：迁移真验（置旧键 false → 关、旧键删）、合集直下真跑三条入队经转换入库全程无窗、关 + 单条开窗可挑、关即藏芯片、深色三窗复原跟随系统、重粘已在库合集开窗报「没有新条目」；如实记：设置窗原生关闭钮真鼠标两次未藏（Ctrl+, 成功，非本票回归）、注册表空壳键经用户拍板删净终态与基线逐字一致（before 快照误删改 reg query 逐字比对）。code-review 两轴无硬违规，修四条（glossary 改名 maybeSmartModeDownload/smartRequests、resolveOpensWindow 共享 smartModeRequests 判据、ui.md 骨架 10 残留句与圆角档补词）后 16/16 复绿。ui.md 骨架 9 重写 / 组件表 +Switch / 偏离与新增 switch 绿、CONTEXT.md +Smart Mode 词条、不立新 ADR。v0.3 票 04（解析窗质量选择升级）：全局五档预设不动，增强只住解析窗档位下拉且仅待挑恰好 1 条 + 类型=视频时生效（grilling 八问定案住票面 Comments）——弹层每项附「实际分辨率p · 编码友好名 · 帧率fps · [约]大小」（永远带实际分辨率，回退诚实；估算带「约」；灰档原因同槽互斥），≥2 条 / 音频 / 主窗纯档位名；ComboBox 加 fitPopupToContent 撑开弹层（delegate 内衬回写 delegateInsets，窗宽封顶，非增强契约不动）。管线：解析时纯函数从 --dump-json 既有 formats 算五档候选（零新增进程；探针实测 4.96s/191KB 已含 formats，缺实报大小者全有 tbr 可估算），住 MediaEntry 记忆only 不进 sidecar；单条批下载（解析窗点下载 / Smart Mode 单条直下 / 该条唯一领走行重试）-f 钉死「候选 id+id/既有档位表达式」兜底链（真窗口抓命令行验 699+251 与 399+140 两例），批量与音频路不动；钉死开关住 AppSession 派发点（pinTierFormats 标记），适配器签名零改动。测试：tst_ytdlpadapter +7（候选排序 / 回退 / 估算 / drc / storyboard / 合流 / 钉死参数）、视觉契约 +1（附注同槽与撑宽）、样张 +2/主题（expected 50→54），全量 ctest 16/16。真窗口验收：浅色单条附注真值（926 MB 1024 进位）、1080p 钉死下载经 MP4·H.264 转换缝入库 ffprobe 验 h264 1080p、合集 3 条纯档位名窄弹层、音频不增强、240p 老视频五档全显实际 240p、深色主窗 Smart Mode 直下不开窗；如实记：运行中窗口不响应注册表+广播的主题切换（Qt 启动读），深色经重启验；增量构建曾致 MediaEntry 布局 ODR 段错误，干净重建复绿。ui.md 骨架 1 / ComboBox 弹层节 / 组件表 TierSelect、CONTEXT.md +格式候选与钉死词条、不立新 ADR。技术栈：Qt 6.8 LTS + MSVC（VS 2022 工具集）+ CMake/Ninja + C++20，CTest 接入 Qt Test，应用服务层主接缝与适配器注入点可测。本文件刻意精简，随决策落地逐节填充。

不要在此添加目录树或代码风格段落。领域词汇见 `CONTEXT.md`，已敲定的决策见 `docs/adr/`，工程约定见 `docs/agents/`，界面契约（颜色/字体/密度/组件归属）见 `docs/design/ui.md`。

## 命令

所有命令都要在 `scripts\devenv.bat` 提供的环境里跑 —— 它负责 MSVC 工具链、Qt 6.8 与 CMake/Ninja 的 PATH 以及 `CMAKE_PREFIX_PATH`。从 Git Bash 调用写作 `cmd //c "scripts\\devenv.bat <命令>"`。

- 配置（首次、或改了 CMakeLists 之后）：`scripts\devenv.bat cmake --preset msvc-ninja`
- 构建：`scripts\devenv.bat cmake --build --preset msvc-ninja`
- 全部测试：`scripts\devenv.bat ctest --preset msvc-ninja`
- 单个测试（看逐条断言输出）：`scripts\devenv.bat ctest --test-dir build/msvc-ninja -R tst_applicationservice -V`
- 运行 GUI：`build\msvc-ninja\octograb.exe`（同样要在 devenv 环境里，Qt DLL 才在 PATH 上）
- 打包发布：`scripts\devenv.bat scripts\package.bat` → `out\OctoGrab-win64\`（单目录，含 Qt 运行时与 app-local MSVC 运行库，解压即运行）与同名 zip。发布包本身不依赖 devenv / Qt / Python。
- VS 2022 里 F5 调 GUI：直接打开本文件夹，配置选 `msvc-ninja`、启动项选 octograb。前提是机器级
  环境已备：系统变量 `CMAKE_PREFIX_PATH` 与系统 PATH 里的 Qt bin（不走 devenv 的入口靠它们）。
  若调试目标列表空白或报 `LNK1104 kernel32.lib`：是 VsDevCmd 崩了、LIB 没注入进去，先查系统
  PATH 里的裸引号（NVIDIA PhysX 遗留项干过这事；`devenv.bat` 里的 `set PATH=%PATH:"=%` 只兜
  命令行的底，兜不到 VS 内部）。VS 断点只覆盖 C++，QML 靠日志与测试。
- 交互式 shell：`scripts\devenv.bat` 不带参数

没有包管理器。唯一依赖是 Qt 6.8.3 的 `msvc2022_64`（Qt Online Installer 安装），靠 `CMAKE_PREFIX_PATH` 定位。`devenv.bat` 默认 `C:\Qt\6.8.3\msvc2022_64` 与 Visual Studio 2022 Community，可用 `OCTOGRAB_QTDIR` / `OCTOGRAB_VSPATH` 覆盖。

lint、格式化、静态分析均未配置。

## 硬性约束

- 未经用户确认不得推送、不得强推、不得删除分支。
- 不静默重构；改动范围限于当前票。
- 不新增或升级依赖，除非票里明确要求。

新规则只在 agent 重复犯同一个错之后追加，不预先编造。

## Agent skills

### Issue tracker

Issue 与 spec 以 markdown 文件形式存放在本仓库的 `.scratch/<feature>/` 下。见 `docs/agents/issue-tracker.md`。

### Triage labels

沿用五个经典角色，标签字符串不变（`needs-triage`、`needs-info`、`ready-for-agent`、`ready-for-human`、`wontfix`）。见 `docs/agents/triage-labels.md`。

### Domain docs

单上下文：仓库根目录一个 `CONTEXT.md` 加 `docs/adr/`。见 `docs/agents/domain.md`。
