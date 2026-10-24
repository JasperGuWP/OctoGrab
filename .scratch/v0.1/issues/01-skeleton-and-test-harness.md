# 01 — 工程骨架与主接缝测试 harness

**What to build:** 可构建的工程骨架与主接缝测试 harness：Qt 6.8 LTS + MSVC（Visual Studio 2026 工具集）+ CMake/Ninja + C++20；CTest 接入 Qt Test；应用服务层公开接口（用户动作 + 后端事件 → 媒体库状态）与适配器注入点就位；一个端到端测试用按脚本发事件的假适配器断言媒体库状态。

**Blocked by:** None — can start immediately

**Status:** done

- [x] 干净配置下 CMake 配置与构建通过
- [x] ctest 至少运行一个主接缝测试且绿：假适配器发出解析与完成事件后，媒体库状态与条目记录符合断言
- [x] 服务层目标不链接 GUI/QML 模块
- [x] 命名与 CONTEXT.md 术语一致（后端、适配器、条目、库目录、临时区）

## Comments

### 2026-10-25 — 实现完成

**落地的东西**

- `CMakeLists.txt` + `CMakePresets.json`：preset `msvc-ninja`，Ninja 生成器，C++20，`qt_standard_project_setup(REQUIRES 6.8)`。构建目录 `build/msvc-ninja/`（已被 .gitignore 覆盖）。
- `scripts/devenv.bat`：唯一的工具链入口，负责 MSVC 环境 + Qt 6.8 + CMake/Ninja 的 PATH 与 `CMAKE_PREFIX_PATH`。`.gitattributes` 新增 `*.bat text eol=crlf` —— cmd.exe 解析不了 LF 的批处理文件。
- `src/core/`（target `octograb_core`，STATIC）：应用服务层。公开头文件在 `src/core/include/core/`，消费者写 `#include <core/...>`。
  - `BackendAdapter`（适配器）：`id()` / `accepts(url)` / `resolve(url)` / `download(entry)`，事件 `resolved` 与 `downloadCompleted`。
  - `ApplicationService`（主接缝）：用户动作 `resolveUrl` / `download`，适配器注入点 `addAdapter`，媒体库状态 `library()` / `resolvedEntries()` / `libraryChanged()`。
  - `MediaLibrary`（库目录）、`MediaEntry`（条目）、`Provenance`（出处）、`BackendId`（后端）。
- `src/app/`（target `octograb`）：QML/Quick 壳，`qt_add_qml_module(... URI OctoGrab)` + `Main.qml`。已实测能起窗口。**本票刻意不链接 `octograb_core`** —— GUI 与服务层的接线（QML 侧的 view model）属票 02，现在连上去只会是个假依赖。
- `tests/`（target `tst_applicationservice`，Qt Test + CTest）：`FakeBackendAdapter` 按脚本发事件、并在自己的临时区里真写出产物文件；两个主接缝测试。

**验收核对**

- 干净配置：`rm -rf build` 后 configure + build 全通过，零 error 零 warning。
- ctest：`tst_applicationservice` 绿，含 `resolvedEntryIsIngestedIntoLibraryWithProvenance`（解析 → 下载 → 条目入库、出处为 yt-dlp 且无水印、产物已离开临时区落进库目录）与 `urlNoAdapterAcceptsIsRejected`。
- 服务层不链接 GUI/QML：`octograb_core` 只链 `Qt6::Core`；它的唯一消费者 `tst_applicationservice` 的 Ninja `LINK_LIBRARIES` 里只有 `Qt6Core.lib` 与 `Qt6Test.lib`，没有任何 Gui/Quick/Qml。对照 `octograb`（GUI）的链接行含 Quick/Gui/Qml/QmlModels 等，说明这套检查是能分辨的。

**刻意留给后续票的缺口**（都不是遗漏，是本票范围外）

- **`BackendAdapter` 的形状与 ADR-0002 冲突，已显式标注在 `src/core/include/core/backendadapter.h`。** 现在这个接口只覆盖「可 URL 驱动」的后端；微信适配器是代理模式，既不实现 `resolve`/`download`，其产物也没有 URL 与内容 ID，进不了这个接口、也进不了按 `sourceUrl` 分派的服务层。票 08 接微信后端时必须重新设计适配器形状（大概率是拆出一个 URL 驱动的子接口 + 一条不走 `download` 的入库路径），别硬塞。
- 后端事件只有 `resolved` 与 `downloadCompleted`。spec 的假适配器策略还提到进度与失败事件：进度属票 02（「下载过程有进度反馈」），失败属票 04（「可读的失败原因与一键重试」）。
- `MediaEntry` 只带平台、内容 ID、标题、来源 URL。spec 里条目的时长、大小、格式、分辨率等元数据属票 02（「子进程解析出条目（标题、时长、大小、分辨率）」）。
- 入库文件名沿用产物在临时区里的名字。统一命名模板与 sidecar JSON 是票 02 的事，届时 `MediaLibrary::ingest` 是唯一的改动点。
- 入库失败（文件移动失败）目前只是不登记条目，不上报原因。可读的失败原因与一键重试属票 04。
- 适配器分派就是「第一个 `accepts(url)` 的适配器」。可配置路由表、专用后端优先、失败回退与单条覆盖都属票 04。`BackendAdapter::id()` 现在还没有调用方，是为票 04 的路由表与票 07 的状态卡留的身份位。
- `resolved` 事件不带请求 URL，隐含「一次只有一个解析在飞」。票 02 接真实异步子进程时可能需要给解析加关联标识。
- 去重键（平台 + 内容 ID）现在是 `applicationservice.cpp` 里一处内联的两字段比较，没有独立类型。票 05 做去重时再决定要不要抽出 `EntryKey`。

### 2026-10-25 — code review 结论

按 `/code-review` 的双轴走了一遍（Standards 轴 + Spec 轴，固定点 `a51055a`）。

- Standards 轴：无硬性违规。CONTEXT.md 术语全部对齐，没有漂进任何 `_Avoid_` 同义词；四个 ADR 均一致；`octograb_core` 只链 `Qt6::Core` 已核实。
- Spec 轴：四个验收项均成立，无范围蔓延。
- 据此改掉的：删掉 `FakeBackendAdapter::setWatermarkFree()`（定义了但没有调用方的测试钩子，票 04 要脚本化出处时再加回来）；把上面那份缺口清单补全（原先漏了进度/失败事件与条目元数据两项）；把 ADR-0002 的形状冲突写进源码注释，按 `docs/agents/domain.md` 的要求显式标注而不是静默覆盖。
- 据此**没有**改的：`BackendAdapter::id()` 保留（理由见上）；平台 + 内容 ID 的 Data Clump 保留（票 05 的地盘）；`mkpath` + `absoluteFilePath` 在 `MediaLibrary::ingest` 与 `FakeBackendAdapter::download` 里的形似重复保留（意图不同，一个是入库一个是产出）。


**环境上的坑（已绕过，记下来省得下次重踩）**

- 本机 `PATH` 里有一条带字面双引号的条目（NVIDIA PhysX 安装器留下的），会让 VS 的开发脚本以 `\Windows was unexpected at this time` 崩掉。`devenv.bat` 在交接前先把 PATH 里的引号剥掉。
- `VsDevCmd.bat` / `vcvars64.bat` 一旦被重定向 stdout 就不会把 `cl.exe` 放上 PATH，**而且照样返回 errorlevel 0**。所以 `devenv.bat` 不重定向它们，改用 `-no_logo` 降噪，并用 `where cl.exe` 作为真正的成功判据。它们会往 stdout 打两行无害的「找不到路径」，忽略即可。
- Qt 在 stderr 不是控制台时会丢弃 QTest 的全部输出，于是 ctest 里失败的测试会一点诊断信息都没有。`tests/CMakeLists.txt` 用 `set_tests_properties(... ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")` 固定住了这一点。
