# 09 — Windows 打包发布

**What to build:** Windows 发布形态：单目录发布（含 Qt 运行时）、提权 manifest、首次运行体验走查；在发布包上对五个验收闭环（YouTube 单链接、抖音默认 + 回退、抖音批量、微信代理、供给与登录态）做人工验收。

**Blocked by:** 08 — 微信代理模式闭环

**Status:** ready-for-human

- [ ] 干净 Windows 机器上解压即运行，不要求预装 Qt 或 Python（自备 douyin-downloader 除外）
- [ ] 微信代理的提权流程在发布包上正常触发
- [ ] 五个闭环的人工验收清单全部通过并记录结果

## Comments

### 2026-10-31 — 「抖音批量」这一环有已知缺口

票面第三个验收项里的五个闭环含「抖音批量」。票 04 实测抖音单条两个后端都被平台 403、
主页要靠上游 Playwright 兜底，那一支的形状决策压在票 11；票 05（2026-10-31 完成）的批量
只驱动 yt-dlp 那条路，明确没碰抖音。所以本票验收时「抖音批量」一环验不过是**已知且已定的**，
清单上如实记录这一环的缺口与原因，不当作发布包的缺陷；等票 11 落地后再补验这一环。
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
      其中「抖音批量」是上一条 2026-10-31 已定的缺口（压在票 11），如实记录、不算发布包缺陷。

**留给人的首运走查（在干净机器上，对着发布包）**：

1. 解压 `OctoGrab-win64.zip` 到任意目录（不装 Qt / Python）；双击 `octograb.exe`。
2. 首运应弹下载确认（供给 yt-dlp 与 wx_channels_download 到 `%LOCALAPPDATA%\OctoGrab\backends`）；
   点确认，等这两张状态卡变就绪；douyin 卡会提示到设置里指向自备目录。
3. YouTube 单链接：粘一条 → 解析出条目 → 下载 → 入库（媒体库能看到、能打开所在位置）。
4. 抖音默认 + 回退：先在设置里指向自备 douyin-downloader 目录并完成 cookie 登录；粘一条抖音链接 →
   默认走 douyin-downloader；被平台 403 时自动回退 yt-dlp，条目上的出处如实标注回退。
5. 抖音批量：**跳过**，记为已知缺口，待票 11 落地后补验。
6. 微信代理：设置页微信卡点「启动代理」→ 弹 UAC（装根证书）→ 选「是」→ 状态卡显示运行中、系统代理
   指向 `127.0.0.1:<port>` → 微信里播放并暂停一条视频号 → 注入的下载按钮出现 → 产物自动入库 →
   「停止代理」后系统代理还原。
7. 供给与登录态：设置页三张卡显示版本 / 可用性 / 登录态；douyin 卡「登录 / 刷新 cookie」能拉起终端。

**Status → ready-for-human**：打包代码已完成并自动验证到此为止，剩下三项的实机部分需要人在干净机器上跑。
