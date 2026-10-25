# 10 — 视觉地基

**What to build:** 把 `docs/design/ui.md` 的契约变成可被后续票 import 的代码：`Theme` 单例（浅/深两套 token 齐备、随系统主题响应式切换）、`OctoGrab.UI` QML 模块骨架、票 02 第一屏必需的六个基础控件覆写。这一票不画任何业务界面，只交付"控件有样子"。

**Blocked by:** 01 — 工程骨架与主接缝测试 harness

**Status:** ready-for-agent

排在 02 之前，因为 `Theme` 与 `OctoGrab.UI` 是票 02/03/05/06/07 的共同前置。它是纯 QML 与资源工作，与 yt-dlp 子进程驱动、解析、入库命名互不依赖，也不共享任何测试接缝，所以单独成票而非塞进 02。

- [ ] `Theme` 单例提供 `ui.md` 颜色表全部 token，浅/深两套值齐备；改 `Qt.styleHints.colorScheme` 后全窗口不重启即变色
- [ ] token 命名遵守映射规则 `group.role` → `groupRole`，与 `ui.md` 的三列表一一对应
- [ ] `OctoGrab.UI` 是可按模块名 import 的独立 QML 模块，后续票不写相对路径
- [ ] `main.cpp` 显式 `QQuickStyle::setStyle("Basic")`，不依赖平台默认 style
- [ ] 基础层覆写完成六个：Button（primary / default / ghost / danger 四变体）、TextField、ComboBox、CheckBox、ProgressBar、ScrollBar；主按钮色由 `accent.emphasis` 派生，不取 Primer 的 `button-primary` 绿
- [ ] 全仓 QML 文件 grep 不到字面色值，间距取值不越出 `space.1..6` 六档
- [ ] `font.pixelSize`、数字列 `tnum`、混排 `contextFontMerging`、`FixedHeight` 行高四条在覆写里生效
- [ ] 深色主题下不出现阴影，层级由 `border.default` 与 `canvas` 亮度差表达
- [ ] 焦点环是 2px + 2px 外偏移，不用加粗边框表达焦点；图标按钮命中区不小于 24×24
- [ ] 回写 `ui.md` 的待实测项：YaHei 实际可用字重、图标字形与码点清单初版、`MultiEffect` 阴影开销结论（不可接受则降级为纯边框分层）

## 验收方式

GUI 不做自动化测试（ADR-0004），本票验收是人工的：临时搭一个样张页，铺开六个控件在浅/深两主题下的 rest / hover / active / focus / disabled 五态，对照 `ui.md` 逐项看过。样张页用完即弃，不进仓库——`ui.md` 只放契约不放预览。
