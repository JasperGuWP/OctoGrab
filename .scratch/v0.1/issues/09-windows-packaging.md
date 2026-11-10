# 09 — Windows 打包发布

**What to build:** Windows 发布形态：单目录发布（含 Qt 运行时）、提权 manifest、首次运行体验走查；在发布包上对五个验收闭环（YouTube 单链接、抖音默认 + 回退、抖音批量、微信代理、供给与登录态）做人工验收。

**Blocked by:** 08 — 微信代理模式闭环

**Status:** done

- [x] 干净 Windows 机器上解压即运行，不要求预装 Qt 或 Python（自备 douyin-downloader 除外）
- [x] 微信代理的提权流程在发布包上正常触发
- [x] 五个闭环的人工验收清单全部通过并记录结果

## Comments

### 2026-10-31 — 「抖音批量」这一环有已知缺口

票面第三个验收项里的五个闭环含「抖音批量」。票 04 实测抖音单条两个后端都被平台 403、
主页要靠上游 Playwright 兜底，那一支的形状决策还没有票；票 05（2026-10-31 完成）的批量
只驱动 yt-dlp 那条路，明确没碰抖音。所以本票验收时「抖音批量」一环验不过是**已知且已定的**，
清单上如实记录这一环的缺口与原因，不当作发布包的缺陷；等那一支落地后再补验这一环。
其余四环（YouTube 单链接、抖音默认 + 回退、微信代理、供给与登录态）不受影响。

### 2026-11-04 — 打包基础设施落地，发布包自足性已验；三个验收项的实机部分转人工

**做了什么**（可复现：`scripts\devenv.bat scripts\package.bat`，产物落 `out\OctoGrab-win64\` 与
`out\OctoGrab-win64.zip`，约 102 MB 目录 / 42 MB zip）：

- `src/app/octograb.manifest`：把执行级别钉成 `asInvoker`，另声明 Win10/11 supportedOS、
  PerMonitorV2、longPathAware、common-controls。经 `target_sources` 内嵌进 exe。
- `src/app/CMakeLists.txt`：加 `install(TARGETS octograb RUNTIME DESTINATION .)` 与一条写
  `version.txt` 的 install(CODE)，于是 `cmake --install --prefix` 把 exe 落到包根。
- `scripts/package.bat`：configure→build→`cmake --install` 到 staging→`windeployqt`
  （`--release --no-compiler-runtime --no-translations --qmldir src/app --qmldir src/ui`）→
  从 `%VCToolsRedistDir%` 拷 app-local MSVC 运行库→用 System32 的 bsdtar 打 zip。

**已在发布包上自动验证（本机）**：

- 自足性：把 Qt 从 PATH 去掉后启动 `out\OctoGrab-win64\octograb.exe`，主窗口正常起来
  （`Get-Process` 报 Title=OctoGrab、Responding=True），QML 从内嵌 `qrc:/qt/qml/OctoGrab/UI`
  解析；唯一一条日志是杀进程那一刻 Thumbnail 的网络缩略图连接关闭（无害）。→「不要求预装 Qt」成立。
- 内嵌 manifest：从发布 exe 抽出的那份含 `requestedExecutionLevel level="asInvoker"`
  + supportedOS + PerMonitorV2 + longPathAware。→ 提权契约的前提成立（主程序不提权，
  只有 `certutil` 那步经 `ShellExecuteExW "runas"` 单独弹 UAC）。
- 运行时齐全：Qt6 各 DLL、`platforms/qwindows.dll`、用到的 QML 模块（Controls.Basic、Dialogs、
  Effects、Layouts、Templates、Window）都在；MSVC 运行库以 app-local DLL 落地
  （`vcruntime140/140_1`、`msvcp140*`），不再需要跑 `vc_redist` 安装器。
- Python 不打包：按 ADR-0003，douyin-downloader 用户自备，发布包不含 Python（设计如此）。
- 全量测试 11/11 绿（打包改动没碰任何被测目标）。

**三个验收项的结论**：

- [ ] 干净机器解压即运行：自足性已用「PATH 去 Qt + app-local CRT」在本机证明；**真·干净机器**
      （全新 Windows、无 VC redist、无 Qt）的实机双击运行待人确认——前提已备齐，差一台干净机器。
- [ ] 微信提权在发布包上触发：前提（exe 为 asInvoker、certutil 走 runas）已验；**真正的 UAC 点击 +
      真微信客户端起代理**属人工，无法自动跑。
- [ ] 五个闭环人工验收：需真实网络 / 账号 / 微信客户端 / 人工点击，按 spec 属人工验收、不进 CI。
      其中「抖音批量」是上一条 2026-10-31 已定的缺口（还没有票承接），如实记录、不算发布包缺陷。

**留给人的首运走查（在干净机器上，对着发布包）**：

1. 解压 `OctoGrab-win64.zip` 到任意目录（不装 Qt / Python）；双击 `octograb.exe`。
2. 首运应弹下载确认（供给 yt-dlp 与 wx_channels_download 到 `%LOCALAPPDATA%\OctoGrab\backends`）；
   点确认，等这两张状态卡变就绪；douyin 卡会提示到设置里指向自备目录。
3. YouTube 单链接：粘一条 → 解析出条目 → 下载 → 入库（媒体库能看到、能打开所在位置）。
4. 抖音登录态与直投：先在设置里指向自备 douyin-downloader 目录并完成 cookie 登录（状态卡的
   「登录 / 刷新 cookie」能拉起终端）；抖音链接按票 17 **直投**本后端，不再先过 yt-dlp 解析，
   也**不跑自动回退**——所以这一环验的是「出处徽章显示 douyin-downloader / 无水印」与
   「失败时话术如实说是平台拦截」，不再是「403 后自动回退 yt-dlp」。
5. 抖音批量：**原记「跳过、已知缺口」，2026-11-10 起要验**（缺口由票 17 退休，见下条）。
   粘一条作者主页链接 → 出一条 URL-only 行 → 下载 → 弹一次可见浏览器窗口（可能要求验证）→
   产物逐条入库成库行、占位行消失。单条视频链接则应如实报平台拦截、且不自动回退。
6. 微信代理：设置页微信卡点「启动代理」→ 弹 UAC（装根证书）→ 选「是」→ 状态卡显示运行中、系统代理
   指向 `127.0.0.1:<port>` → 微信里播放并暂停一条视频号 → 注入的下载按钮出现 → 产物自动入库 →
   「停止代理」后系统代理还原。
7. 供给与登录态：设置页三张卡显示版本 / 可用性 / 登录态；douyin 卡「登录 / 刷新 cookie」能拉起终端。

**Status → ready-for-human**：打包代码已完成并自动验证到此为止，剩下三项的实机部分需要人在干净机器上跑。

### 2026-11-10 — 重新打包复验：自动可验的部分再过一遍并补强一条，三个验收项仍待人

票 16/17 落地后重跑 `scripts\devenv.bat scripts\package.bat`，exit 0，产物
`out\OctoGrab-win64\`（102 MB / 1359 文件）与 `out\OctoGrab-win64.zip`（39.8 MB / 1418 条目、
单一顶层目录）。**本次新增的一条自查比 2026-11-04 那次更强**：

- **解压到仓库外再跑，证明包不依赖构建树。** 用 System32 的 bsdtar 把 zip 解到
  `%TEMP%\octograb-extract-test\`，把 PATH 里所有含 `Qt` 的条目滤掉后启动那一份 exe：进程存活、
  `MainWindowTitle=OctoGrab`、`Responding=True`、`Get-Process` 报的 `Path` 确为临时目录里的副本。
  11-04 那次是「原地去 Qt PATH 启动」，只证明了不依赖 Qt 安装；这一次连 `build/` 与仓库路径一起
  排除了——「解压即运行」里「解压到哪都行」那半句第一次有了证据。验完临时目录已删。
- 内嵌 manifest 从发布 exe 原样抽出复核：`requestedExecutionLevel level="asInvoker"` +
  common-controls 6.0 + `dpiAwareness=PerMonitorV2, PerMonitor` + `longPathAware=true` +
  supportedOS `{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}`（Win10 与 Win11 共用这一个 GUID）。
  提权契约前提不变：主程序不提权，只有 `certutil` 那步经 `ShellExecuteExW "runas"` 单独弹 UAC。
- 运行时齐全：Qt6 各 DLL、`platforms/qwindows.dll`、`qml/QtQuick/{Controls,Dialogs,Effects,
  Layouts,Templates,Window,LocalStorage,NativeStyle,Particles,Shapes,VectorImage}` 与
  `qml/QtQml/{Models,WorkerScript,XmlListModel}`；Controls 下七种风格全在（windeployqt 默认行为，
  未按需裁剪，代价是体积不是正确性）；MSVC 运行库以 app-local DLL 落地 10 个
  （`vcruntime140`/`140_1`/`140_threads`、`msvcp140`/`_1`/`_2`/`_atomic_wait`/`_codecvt_ids`、
  `concrt140`、`vccorlib140`）。包里搜不到 `Qt6*d.dll`，无 debug 运行时泄漏。
  `version.txt` = `OctoGrab 0.1.0`。OctoGrab 自己的 QML 不在 `qml/` 下——它内嵌在
  `qrc:/qt/qml/OctoGrab/UI`，符合预期。
- 全量 ctest **12/12** 绿（11-04 那次是 11/11，票 17 之后 target 数没变、断言变多了）。

**三个验收项仍然一个都没勾**：差的不是证据，是一台真·干净机器（全新 Windows、无 VC redist、无 Qt）、
真微信客户端与真 UAC 点击——这三样按 spec 属人工、不进 CI，本次没有改变它们的性质。

**走查清单第 4、5 步已就地更正**（抖音那两环的形状被票 17 / ADR-0010 改掉了）：第 4 步不再是
「403 后自动回退 yt-dlp」而是「直投 + 不回退 + 出处与失败话术如实」；第 5 步「抖音批量」由
**跳过**改成**要验**，缺口已由票 17 退休（主页链接的真上游闭环 2026-11-10 实测成立，见票 17
落地记）。所以本票现在是 v0.1 唯一未收口的票，且「五个闭环」里抖音那两环要按新形状验。

### 2026-11-10 — 实机人工验收通过，三个验收项勾上，Status → done，v0.1 收口

用户在发布包上跑完实机人工验收并报告通过、未上报问题：干净机器解压即运行、微信代理的提权
流程正常触发、五个闭环全部走通（含按新形状验的抖音两环——直投不回退与主页链接批量）。
记录方式是**用户报告**、不是本会话实测；本会话能自动验的部分见上一条（解压到仓库外 + 去 Qt
PATH 启动、内嵌 manifest、运行时齐全、ctest 12/12），两边合起来支撑这三个勾。

2026-10-31 那条「抖音批量是已知缺口」自本票起作废：缺口由票 17 接住并落地，走查清单第 5 步
已按直投后的形状就地更正、这次也照新形状验过。

**v0.1 全部票收口**：01–08、10、11、13–17 done，12 wontfix，09 done。

**顺带结掉票 02 挂在本票名下的一笔债。** 票 02 落地记写着「合并多格式需要 ffmpeg 在 PATH 上……
票 09（Windows 打包）必须决定 ffmpeg 怎么随应用分发，否则用户装了 OctoGrab 却下不到 1080p」。
本次核实发布包**不含** ffmpeg（`find out/OctoGrab-win64 -iname '*ffmpeg*'` 为空），而这不再是缺口：
答案在运行时供给而不是打包——`BackendId::Ffmpeg` 是受管后端之一（`provisioning.cpp:43`，上游
`GyanD/codexffmpeg` 的 essentials zip，约 110 MB），yt-dlp 装完即触发 `ensureFfmpegSupply()`
（`provisioning.cpp:472`），且受管 yt-dlp 生效时把 `--ffmpeg-location` 指到受管那一份
（`appsession.cpp:916`），合流不再依赖用户 PATH 上碰巧有没有 ffmpeg；用户自备 yt-dlp 时递空串、
由它自己找。所以「干净机器下不到 1080p」这个担心由票 07/13 那条供给链接住，不是本票的事。
