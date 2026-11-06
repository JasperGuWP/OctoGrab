# Qt 6.8 LTS + MSVC + CMake，C++20

宿主工具链定为 Qt 6.8 LTS（标准支持至 2029-10，是当下唯一支持期覆盖产品维护期的 LTS）、MSVC 工具集（用户已安装 Visual Studio 2026）、CMake + Ninja 构建、C++20。Qt 6.8 官方预编译为 v143 构建，以更新的 MSVC 工具集链接它属于微软 v14 ABI 前向兼容承诺的常规用法；若个别模块不兼容，回退路径是并存安装 VS 2022 Build Tools。

被否决的替代方案：最新 feature 版 Qt（标准支持仅一年，维护期要自己追升级）、MinGW 构建（省一个 IDE 安装，但在个别 Windows API 与第三方二进制上更多坑）。

## 修订 2026-11-06：MSVC 工具集切到 VS 2022，Qt 版本停在 6.8.3

宿主 IDE 从 Visual Studio 2026 换成 VS 2022 Community（工具集 v143 14.44），Qt 6.8.3 重装为 `msvc2022_64`。这正是本文原已写明的回退路径，而且比 VS 2026 更对路：Qt 6.8 官方预编译本就是 v143 构建，现在链接方与构建方同一工具集，「v14 ABI 前向兼容」那条论据不再需要动用。`scripts\devenv.bat` 的 `VSPATH` 默认值随之指向 `C:\Program Files\Microsoft Visual Studio\2022\Community`。

决策不变：Qt 6.8 LTS + MSVC + CMake/Ninja + C++20。切换后复验：全量 ctest 12/12（含 `tst_uifont`、`tst_visualfoundation`、`gallery_preview`），发布包的 app-local CRT 由 `Microsoft.VC143.CRT` 铺出，exe 仍是 Windows GUI 子系统。

前提有变，同日决定不迁版本：Qt 6.12 LTS 已于 2026-09-30 发布（5 年维护至 2031-09），本文「6.8 是当下唯一支持期覆盖产品维护期的 LTS」不再成立——评估后仍停在 6.8.3。理由两条。一是版本过新：6.12 发布仅五周，KDE Plasma 6.8.0（2026-10-14）仍只要求 Qt 6.11，qmlpreview 的多个缺陷在 6.12.0 之后才修，界面回归无从归因，而本仓库技能里每条 QML 视觉结论（字体族解析、WebP 插件缺失、`colorScheme` 可写、QTP0005）都在 6.8.3 上实测。二是新接口的先验缺失：官方文档齐全，但大模型对 6.12 新 API 的训练覆盖近乎为空，失效模式不是「不会写」而是「写出听起来合理却不存在的接口」——本次调研实测到一例，多篇二手文章都在讲的 `qt_add_qml_preview()` 在 whatsnew612 与 6.12.0 release note 里验证不到，真实机制是 CMake 自动生成的 `<exe>_qmlpreview` 构建目标。

接受其代价，这条代价是硬的：开源渠道的 6.8 补丁线已冻结在 6.8.3。`download.qt.io/online/qtsdkrepository/windows_x86/desktop/` 里 6.8 的条目只到 `qt6_683`，归档中的 6.8.4 / 6.8.5 只有源码目录（`submodules/`、`single/`），没有 Windows 二进制——此后 6.8 线的 bug 修复与安全更新不再有现成的开源安装包可拿。出路两条：真需要补某个具体洞时从源码自建 6.8.x；或把「跟下一个 LTS」当成 v0.2 与 v0.3 之间的常规动作而不是紧急动作。Win10 不受本次决定影响（6.8 全程支持 Win10；官方声明 6.12 是最后一个支持 Win10 的版本，6.13 起放弃）。

不迁版本的确定缺口，记下来免得下次重新论证：拿不到 6.12 的 `static_compiler_runtime`（Hybrid CRT 免 VC++ Redistributable，正是票 09「干净机器双击」的省力路径，现在继续靠 app-local VC143 CRT）、QML 热重载、以及 QRangeModel（`entrylistmodel.cpp` + `backendstatusmodel.cpp` 合计 1208 行的手写模型管道仍归自己维护）。另有一条不属于版本：6.8.3 缺 `qwebp.dll` 是安装器里 `Qt Image Formats` 这个 addon 没勾（在线仓库中 `Default=false`），要 WebP 缩略图就勾组件，与升不升 6.12 无关。
