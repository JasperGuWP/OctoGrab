# 01 — 工程骨架与主接缝测试 harness

**What to build:** 可构建的工程骨架与主接缝测试 harness：Qt 6.8 LTS + MSVC（Visual Studio 2026 工具集）+ CMake/Ninja + C++20；CTest 接入 Qt Test；应用服务层公开接口（用户动作 + 后端事件 → 媒体库状态）与适配器注入点就位；一个端到端测试用按脚本发事件的假适配器断言媒体库状态。

**Blocked by:** None — can start immediately

**Status:** ready-for-agent

- [ ] 干净配置下 CMake 配置与构建通过
- [ ] ctest 至少运行一个主接缝测试且绿：假适配器发出解析与完成事件后，媒体库状态与条目记录符合断言
- [ ] 服务层目标不链接 GUI/QML 模块
- [ ] 命名与 CONTEXT.md 术语一致（后端、适配器、条目、库目录、临时区）
