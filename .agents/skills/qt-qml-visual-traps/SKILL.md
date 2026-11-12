---
name: qt-qml-visual-traps
description: Qt 6.8 QML 视觉层已实测确认的陷阱与验证手法——颜色十六进制顺序、Qt.transparent、字体族解析、主题切换、QML 模块 CMake 接线、控件覆写、无头测试假绿。写或改 OctoGrab.UI（Theme / 控件覆写 / 样张页 / src/ui 的 CMake）之前先读；排查"颜色不对、字体掉了、深色没生效、import 不到模块、测试明明跑了却是绿的"时也读。
---

下面每一条都是在本仓库（Qt 6.8.3 msvc2022_64 + MSVC + Ninja）实测过的，不是从文档推的。
复现命令见 `references/probes.md`。

## 颜色

- **8 位十六进制在 QML 里是 `#AARRGGBB`，Primer/CSS 是 `#RRGGBBAA`。** 把 `docs/design/ui.md`
  或 Primer 的值直接粘进 QML 会静默出错色：`"#d1d9e0b3"`（契约里的 border.muted）在 Qt 里是
  alpha=0xd1 的 `#d9e0b3` 黄绿。抄 8 位值必须换序，Theme.qml 里每行行尾留了契约原值当对照。
- **`Qt.transparent` 给的是不透明黑**（实测 `.a === 1`）。要透明用 `Qt.rgba(0, 0, 0, 0)` 或
  `Theme.transparent`。`"#00000000"` 是对的（alpha 在前）。
- `String(color)` 走 `QColor::name()`，**丢掉 alpha**，不能用来验透明度；比 alpha 用 `color.a`。
- `Qt.colorEqual(a, b)` 在任一参数是 `undefined` 时**抛 "Invalid arguments"**。看到这个异常，
  八成是属性路径没解析到（例如透过 `control.background` 访问自定义属性——模板里 background 的
  静态类型是 `Item`）。要么先 `var surface = control.background` 再取（走动态查找），
  要么断言控件自己暴露的公开属性。
- **`var snapshot = someColorProperty` 存的是活引用，不是快照**：主题切换后 snapshot 跟着变，
  "切换前后应该不同"这类断言永远为假。要快照就转成字符串（`String(color)`）或取分量
  （`color.r`）。注意 `String(color)` 丢 alpha，只适合不透明色。

## 字体

- **QML 的 font 值类型只有单值 `family`，没有 `families`。** 逗号列表不生效：
  `font.family: "甲, 乙"` 实测解析成 Tahoma。中英混排的多族列表只能在 C++ 侧给
  （`QFont::setFamilies`）：本仓库在 `src/app/fontsetup.cpp` 把应用默认字体设成
  `[Segoe UI Variable, Microsoft YaHei UI]`，QML 一律不写 `font.family`、靠继承拿。
- **Qt 对 Han 的系统回退是 `SimSun`，不是雅黑。** `contextFontMerging` 只改回退的合并粒度，
  `setStyleHint(SansSerif / System / ...)` 也改不了落点（均实测）。QML 里显式设了单族 UI 族，
  中文就掉宋体——首版界面整片宋体就是这么来的。
- **验回退落点要排文本看字形，`fontInfo.family` 只报主族。** 手法：C++ 里 `QTextLayout`
  排一遍字符串，逐 `glyphRuns()` 取 `rawFont().familyName()`（见 `tests/tst_uifont.cpp`）；
  拉丁与中文落在不同 run 上，一眼看出混排各用了哪个族。
- **可变字体的实例名匹配不到。** `Segoe UI Variable Text` / `Display` / `Small` 在 Qt 6.8 全部
  解析失败（掉 Tahoma），只有总族名 `Segoe UI Variable` 能匹配，且实体档齐全
  （Light / 350 / Regular / SemiBold / Bold / Black，`font.weight: 600` 拿到真 SemiBold）。
  同理 `Microsoft YaHei UI Light`、`Segoe UI Semibold` 也匹配不到。
- **族名匹配不到时 Qt 静默替换，画面上看不出来**，只有 `fontInfo.family` 说实话——但它只报
  主族，混排时中文实际落在哪个族它看不见（见上面 glyph run 那条）。
  探测手法：一个隐藏 `Text`（不挂到场景也行，放进 `QtObject` 单例的属性里都能解析），
  比 `probe.fontInfo.family === 请求的族名`。Theme.qml 用这招在启动时体检，缺字体就
  `console.error` + `Qt.quit()`——本程序不做字体回退。
- `Microsoft YaHei UI` 实体字重只有 290 / 400 / 700：**请求 600 会匹配到实体 Bold(700)**，
  不是合成粗体；请求 500 才触发合成。`font.preferTypoLineMetrics: true` 能把 YaHei 14px 的
  默认行高从 18 压到 15。
- 图标字体 `Segoe Fluent Icons` 与 `Segoe MDL2 Assets` **共用同一批码点**（E70D 下拉箭头、
  E73E 勾、E711 关闭、E768 播放、E74D 删除、E713 设置、E838 文件夹、E71B 链接、E946 信息、
  E7BA 警告等实测两族都有），Win10 回退不会缺字形。**但"两族都收"不等于"字形对"**：
  E72C / E777 / E8CB / E9CE 两族都收、都不报缺字形，画出来却是刷新、逆时针环形箭头、
  上下箭头、圆圈问号。验码点要把两族字体栅格化出来比对形状、或看样张人审图，别只问字体收不收。

## 主题（浅/深）

- `Qt.styleHints.colorScheme` 带 NOTIFY，**在真平台上可写**，写完绑定当场重算，不用重启窗口。
- **`-platform offscreen` 下 colorScheme 恒为 0(Unknown)，写入被忽略**，`QT_COLOR_SCHEME=dark`
  也没用；而且 offscreen **完全没有字体库**（会打印 "Cannot find font directory"）。
  所以任何涉及深色主题或字体的测试都必须跑真平台，代价是闪一个窗口。别为了"不弹窗"
  把断言 skip 掉——skip 掉的深色等于没测。

## QML 模块接线（CMake）

- 纯 QML 模块（没有 C++ 类型）做成 `qt_add_library(... STATIC)` + `qt_add_qml_module` 时，
  **必须加 `NO_PLUGIN`**。默认会生成 `plugin <name>plugin` 写进 qmldir，静态库形态下引擎在
  `:/qt/qml/<URI>` 找不到那个动态插件，整个 import 失败；而且报错会指到**依赖它的模块**上
  （"No module named OctoGrab found"），非常有误导性。用 `QML_IMPORT_TRACE=1` 才看得清。
- 设 `set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qt/qml")`，让构建产物按 URI 落位。
  不设的话 Qt 会在 configure 时警告输出目录不以 `OctoGrab/UI` 结尾，qmllint 也找不到模块。
- 消费方 `qt_add_qml_module(... IMPORTS TARGET octograb_ui)`（QTP0005，6.8 起）+
  `target_link_libraries`。`add_subdirectory(src/ui)` 要在 `src/app` 之前。
- **同一模块内的兄弟类型和单例不用 import**（Theme / FocusRing / ControlSurface 直接用）。
  别给模块写 `IMPORTS QtQuick.Controls`，那会透过 qmldir 传染给消费方，制造 Button 二义性。
- 构建目录里的 qmldir 带 `prefer :/qt/qml/...`，指向只有链接了该模块的可执行文件里才有的资源副本。
  外部工具（`qml.exe` / `qmltestrunner.exe`）要用文件系统副本，得把 `prefer` 那行去掉；
  或者让测试可执行文件自己 link 这个模块（资源就在，最省事）。

## 控件覆写

- **`TextField` 的 QML 原型是 `TextInput` 而不是 `Control`**：没有 `horizontalPadding` /
  `verticalPadding`，只能用 `padding` 加四条边各自的 padding。Button / CheckBox / ComboBox 是
  Control 派生，两个都有。
- **`ComboBox` 的 `delegate` 挂在控件上，不是挂在 `popup` 里**（Popup 没有 delegate 属性）。
  下拉项文字用 `control.textAt(index)`，别自己去捅 model / textRole。
- **`Item.visible` 读回来是"有效可见性"**：祖先没上屏（offscreen、没 show 的窗口）时恒为 false。
  状态要能在无头环境里断言，就用 `opacity` 驱动 + `visible: opacity > 0`，读 `opacity`（本值）。
- `AbstractButton.down` **可写**，`Control.hovered` **只读**（只能靠真鼠标移动产生）。
  QtTest 里用 `mouseMove(item, x, y)` 造 hover，用 `down: true` 造按压。
  **但本机合成 hover 实测不送达**（票 22：测试窗口 requestActivate 后 mouseMove 仍 hovered=false；
  样张页那串「hover 未送达」警告同因）。悬停那半的验收留真窗口真鼠标（computer-use 落鼠标），
  契约测试只断言机器可查的那半（tooltip 文案绑定、灰掉语义），别写一条永远红的 hover 断言。
- **disabled 项整棵子树收不到悬停事件**（票 22 实测）：`enabled: false` 的盒子上 HoverHandler
  不触发，垫一层显式 `enabled: true` 的子 Item 也逃不掉（投递看有效 enabled）。要「灰掉 +
  原因 tooltip」就别用 enabled 表达灰掉：盒子保持 enabled，另立 `interactive` 属性管外观/点击/
  焦点（FormatSelect 先例），悬停与 tooltip 才活得下来。
- 焦点环要"2px 描边 + 2px 外偏移"：描边画在自身边界内侧，所以 `anchors.margins` 要外扩
  `offset + width`（=4），圆角同样加 4 才与宿主同心。
- 悬停/按压别给 `color` 做补间（契约只允许动 opacity 与 transform）：底色画 rest 色，
  上面叠一层 hover/active 色，动它的 `opacity`。
- **`Behavior` 不能挂在 `readonly` 属性上**：补间期间 Behavior 要往属性里写值，
  `readonly property real x` 配 `Behavior on x` 编译期报
  `Invalid property assignment: "x" is a read-only property`。坑在报错位置：
  第一现场是被 import 的模块内部（`qrc:/qt/qml/OctoGrab/UI/Button.qml:49`），
  而消费方测试只给一句 `Type Button unavailable` + 自己文件的行号，整个模块的类型
  一起消失。看到 "Type X unavailable" 先去翻被 import 模块自己的编译错误，别在消费方找。
- `MultiEffect` 没有 `shadowOnly`，而且**阴影很容易整圈画不出来**（本机 Windows + D3D11 实测）：
  `anchors.fill` 钉死尺寸时 `autoPaddingEnabled`（默认开）想按 `blurMax` 自己撑 item，两者打架，
  阴影被裁没；关掉 autoPadding 手工给 `paddingRect` 会出一圈硬边；`anchors.centerIn` 交给
  autoPadding 则什么都不画。票 10 最终按 ui.md 的退路降级成纯边框分层。要再用 MultiEffect，
  先拿样张页的阴影格验一遍再写进控件。
- **Basic 的 `TabBar` 会把不足一屏的 tab 均分拉宽**（票 03 实测）：它的 contentItem 是 ListView，
  窗口一撑开四个 tab 各占四分之一，选中指示条变成 250px 宽的蓝条。给 `TabButton` 显式
  `width: implicitWidth` 才钉得住。也别想着把 contentItem 换成 `Row` 省事：TabBar 的按钮在
  `contentModel`（ObjectModel）里，**只有 view 会领养它们**，Row 当 contentItem 的结果是
  一个 tab 都不画。
- **图标码点别信记忆，`E72C` 是刷新不是播放**（ui.md 的候选清单就写错过，票 03 在真窗口抓到）。
  播放是 `E768`。新码点进 Theme 之前先在真窗口或样张页看一眼字形。

## 测试

- **假绿警告**：QML 单例里的 `Qt.quit()`（或缺字体触发的退出）会让 QtQuickTest 以退出码 0 结束、
  一个测试都没跑，而 ctest 显示 Passed。判断测试有没有真跑，看 `ctest -V` 里的
  `Totals: N passed`，别只看 ctest 的汇总行。
- quicktest 的 `tst_*.qml` 扫描是**递归**的。给人看的样张页别用 `tst_` 前缀，
  用 `-input <file.qml>` 显式跑（非 `tst_` 名字也能被 `-input` 接受）。
- `QUICK_TEST_MAIN` 之外可以自己写 main：`quick_test_main(argc, argv, name, sourceDir)`，
  顺手 `QQuickStyle::setStyle("Basic")`，样张里没覆写的控件（ScrollView 等）才不会走平台默认 style。

## 权威来源

- 颜色 token 的真相在 `@primer/primitives`：
  `https://unpkg.com/@primer/primitives@<ver>/dist/css/functional/themes/{light,dark}.css`。
  按钮类 token 会解析到 `--control-*` 变量，要再查一层。ui.md 现有值已逐行核对过，一致。
- 查某个 QML 类型到底有哪些属性，别猜也别只信文档：本机
  `C:\Qt\6.8.3\msvc2022_64\qml\<模块>\plugins.qmltypes` 里 grep `name: "xxx"` 最准。
- 系统里有哪些字体族/字面：PowerShell + PresentationCore 枚举
  `[System.Windows.Media.Fonts]::SystemFontFamilies` 与 `FamilyTypefaces`（DirectWrite，和 Qt 同源）。
