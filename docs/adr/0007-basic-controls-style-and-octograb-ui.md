# 控件基线用 Basic style，外观自建 OctoGrab.UI 模块

Qt Quick Controls 提供 Basic / Fusion / Material / Universal / Imagine 五种 style。Material 与 Universal 自带 `Material.theme`、`Universal.accent` 这类附加主题属性，能免费给出一套观感；决定不用它们，改用 Basic 作基线，外观全部由独立的 `OctoGrab.UI` QML 模块自建，`main.cpp` 里显式 `QQuickStyle::setStyle("Basic")` 而不依赖平台默认。

理由是主题入口只能有一个。Material/Universal 管的正好是我们要覆写的东西，一旦引入，`Theme.fgMuted` 与 `Material.primary` 就成了两条都能改按钮颜色的路，不同票会各走一条，同一屏出现两种蓝。Basic 给完整的控件行为（焦点、键盘、弹出定位）而不给外观，正合需要。

代价：约 12 个控件要各写一份 visual 覆写，票 02 会先撞上 Button、ComboBox、CheckBox、ProgressBar、ScrollBar 五个。这是 ADR-0004 选 QML 时已接受代价的延续。
