# OctoGrab

兼容多个上游后端的视频聚合下载工具：只适配、不修改上游，把 yt-dlp、douyin-downloader、wx_channels_download 统一到同一个桌面界面与媒体库。

## 现状

v0.1 的票 01–08、10、11、13–16 已完成，12 置 `wontfix`；只剩票 09（Windows 打包）在 `ready-for-human` —— 打包基础设施与发布包自足性已验，剩实机人工验收：干净机器双击、真微信客户端起代理、五个闭环。其中「抖音批量」是 2026-10-31 已定的缺口，由票 17 接住（主页链接的唯一活路是直投），票 17 落地前那一环验不过是预期内的。票 13（供给双链路互备，ADR-0008）不在 v0.1 原范围，是后补的韧性票：探测定首选域名、原生与 gh-proxy 镜像运行时互为备份。票 14–16（2026-11-09 grilling 定案）同样不在 v0.1 原范围，是后补的交互票：操作条加反选、解析完滚到新批次首行并把批次大小说出来、单条链接一步下载（ADR-0009，弹窗承载解析结果在那里被否）；三张均已落地，票 16 的活抖音出处徽章、抖音覆盖逃生门与自动下载失败态三样留人工验收（需活后端/外网，见其落地记）。票 17（抖音直投，ADR-0010，2026-11-09 grilling 定案）同样不在 v0.1 原范围，是后补的路由票：抖音链接跳过解析、直投 douyin-downloader（URL-only 行作载体、主页链接走浏览器兜底且全量产物入库、单条链接如实报平台拦截），现 ready-for-agent，顺带接住 2026-10-31 已定的抖音批量缺口。技术栈：Qt 6.8 LTS + MSVC（VS 2022 工具集）+ CMake/Ninja + C++20，CTest 接入 Qt Test，应用服务层主接缝与适配器注入点可测。本文件刻意精简，随决策落地逐节填充。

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
