# 10 — 视觉地基

**What to build:** 把 `docs/design/ui.md` 的契约变成可被后续票 import 的代码：`Theme` 单例（浅/深两套 token 齐备、随系统主题响应式切换）、`OctoGrab.UI` QML 模块骨架、票 02 第一屏必需的六个基础控件覆写。这一票不画任何业务界面，只交付"控件有样子"。

**Blocked by:** 01 — 工程骨架与主接缝测试 harness

**Status:** done

排在 02 之前，因为 `Theme` 与 `OctoGrab.UI` 是票 02/03/05/06/07 的共同前置。它是纯 QML 与资源工作，与 yt-dlp 子进程驱动、解析、入库命名互不依赖，也不共享任何测试接缝，所以单独成票而非塞进 02。

- [x] `Theme` 单例提供 `ui.md` 颜色表全部 token，浅/深两套值齐备；改 `Qt.styleHints.colorScheme` 后全窗口不重启即变色
- [x] token 命名遵守映射规则 `group.role` → `groupRole`，与 `ui.md` 的三列表一一对应
- [x] `OctoGrab.UI` 是可按模块名 import 的独立 QML 模块，后续票不写相对路径
- [x] `main.cpp` 显式 `QQuickStyle::setStyle("Basic")`，不依赖平台默认 style
- [x] 基础层覆写完成六个：Button（primary / default / ghost / danger 四变体）、TextField、ComboBox、CheckBox、ProgressBar、ScrollBar；主按钮色由 `accent.emphasis` 派生，不取 Primer 的 `button-primary` 绿
- [x] 全仓 QML 文件 grep 不到字面色值，间距取值不越出 `space.1..6` 六档（例外：Theme.qml 是 token 唯一出处，tests/tst_visualfoundation.qml 里是契约表的镜像字符串）
- [x] `font.pixelSize`、数字列 `tnum`、混排 `contextFontMerging`、`FixedHeight` 行高四条在覆写里生效
- [x] 深色主题下不出现阴影，层级由 `border.default` 与 `canvas` 亮度差表达（浅色同样不出：MultiEffect 实测画不出阴影，降级见 ui.md「阴影」一节）
- [x] 焦点环是 2px + 2px 外偏移，不用加粗边框表达焦点；图标按钮命中区不小于 24×24
- [x] 回写 `ui.md` 的待实测项：YaHei 实际可用字重、图标字形与码点清单初版、`MultiEffect` 阴影开销结论（不可接受则降级为纯边框分层）

## 验收方式

样张页不再用完即弃，作为测试资产留在 `tests/gallery/`（跑法与产物见同目录 README）：
`ctest -R gallery_preview` 会开真窗口逐格移鼠标，往 `build/<preset>/tests/shots/` 出
「一个控件 × 一个状态 × 一套主题」的小图，人工对照 `ui.md` 看。机器可查的部分在
`tests/tst_visualfoundation.qml`（14 个测试函数、随票增长，浅/深两套都验）。

VM 复验已豁免（2026-10-25 用户决定不跑）。它想验的三件事有两件已由别的路径兜底：干净环境 /
部署形态由 windeployqt 自包含包在本机独立跑通（`build/gallery-bundle`，不装 Qt 也能出齐图）；
字体 fail-fast 的报错行为在 offscreen 无字体环境里实际触发过一次，文案已验。剩下的唯一未知是
"Win10 真机用户看到报错后愿不愿意装字体"——产品问题而非测试缺口，ui.md「字体」「图标」两节
已把"缺族就报错、装上再启动"写成明牌。

## 补记：2026-11-01 验收复测

首验没签，返工后复测通过。三条发现都不在契约表本身，在验收物与派生系数上：

1. **样张 hover 列整列无效。** `grabToImage` 按子树离屏渲染，窗口没真收到 hover 也照样出图；
   后台会话里鼠标事件送不达，hover 列静默变成 rest 态的假图，首验拿它当证据看了两轮。
   样张页现在送不达时打 `GALLERY 警告 hover 未送达`、该列作废（README 同记），
   前台真桌面跑才作数。等待本身不缺：`wait(450)` 已盖过 120ms 淡入。
2. **深色按压底过浅。** 首版 `Qt.lighter(accent.emphasis, 1.25/1.4)` 走 HSV、V 一封顶就掉饱和，
   按压底被冲成 `#6ca5ff`/`#ff9f9b`，白字只剩 2.48/1.97:1。改显式 token `#3a80ed`/`#508fef`
   （向白固定比例混合，白字 3.83/3.23:1）；深色 danger 两态与浅色同向 `Qt.darker`
   （红在深底上本就亮，rest 3.33:1，提亮只会掉对比度）。对比度下限在 ui.md 记两档：
   画布文本 4.5:1、填充按钮白字三态 ≥3:1，`test_filled_button_contrast_floor` 盯着。
3. **shots/ 12 张残留**（firstscreen / ticket06 旧命名）已删；README 的出图数不再写死。

复测：ctest 11 项全过（tst_visualfoundation 16 条断言组），样张渲染色与声明值逐一对上
（深色按压 `#508fef` / `#bf3e38`，白字 3.22 / 5.30:1）。hover 列在后台会话按警告作废；
2026-11-02 用户认可该约定并签收本票，前台桌面的 hover 过目转为长期约定，不挂在本票上。
