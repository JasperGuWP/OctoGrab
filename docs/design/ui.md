# OctoGrab 界面契约

本文件定义跨票不变的视觉与结构规则。判据只有一条：**跨票不变的写在这里，随票变化的写在票里。**

验收本文件的判据：票 02 只凭本文件加票面，就能画出第一屏，全程不需要向任何人问一个视觉问题。

不在此文件的内容：某个具体屏幕的交互流与状态清单（在票里）、后端行为与路由规则（在 `spec.md` 与 `docs/adr/`）、领域词汇（在 `CONTEXT.md`）。本文件不含截图与 HTML 预览——预览物易过时且不能当真相来源。

## 主题

浅色与深色双主题，从第一天同时落地，不允许"先做浅色以后补深色"。

默认跟随系统：`Qt.styleHints.colorScheme`（Qt 6.5 起有属性，6.8 起可写），监听 `colorSchemeChanged`。设置页提供三态覆盖：跟随 / 浅 / 深；选后两者时调 `setColorScheme()`，选回跟随时调 `unsetColorScheme()`。

深色主题下阴影基本不可见，层级只能靠边框与 `canvas` 亮度差撑——见「阴影」一节。

## 颜色 token

命名照搬 Primer（`@primer/primitives` 的 functional themes），不重新发明词汇：看到 `accent.fg` 可直接查 Primer 权威定义，本文件不必解释每个词是什么。QML 属性名不能带点，映射规则固定为 `group.role` → `groupRole`。

**8 位十六进制的顺序**：本表按 Primer/CSS 写 `#RRGGBBAA`；QML 的 8 位十六进制是 `#AARRGGBB`，直接粘会把 alpha 当红通道（`#d1d9e0b3` 在 Qt 里是 alpha=0xd1 的 `#d9e0b3` 黄绿）。`Theme.qml` 已换成 Qt 顺序，行尾注释留本表原值对照。

判据：下表每一行都必须能指出界面上哪一处用它。Primer 有但本表没收的 token 一律不用——遇到缺 token 就回到这张表加一行，而不是在 QML 里写字面色值。

### 底、字、边框

| Primer 名 | QML 属性 | 浅色 | 深色 | 用在哪一处 |
|---|---|---|---|---|
| `canvas.default` | `canvasDefault` | `#ffffff` | `#0d1117` | 窗口与列表底色 |
| `canvas.subtle` | `canvasSubtle` | `#f6f8fa` | `#151b23` | 工具条、tab 栏、Card 底 |
| `canvas.inset` | `canvasInset` | `#f6f8fa` | `#010409` | 粘贴框与搜索框的内凹底 |
| `fg.default` | `fgDefault` | `#1f2328` | `#f0f6fc` | 条目标题、正文、控件文字 |
| `fg.muted` | `fgMuted` | `#59636e` | `#9198a1` | 元数据行、分组说明、图标次要态、滚动条滑块悬停与拖动 |
| `fg.disabled` | `fgDisabled` | `#818b98` | `#656c76` | 灰掉的档位项、禁用按钮文字、滚动条滑块静置态 |
| `fg.onEmphasis` | `fgOnEmphasis` | `#ffffff` | `#ffffff` | 主按钮与强调徽章上的字 |
| `border.default` | `borderDefault` | `#d1d9e0` | `#3d444d` | 控件边框、Card 边框、进度条底槽 |
| `border.muted` | `borderMuted` | `#d1d9e0b3` | `#3d444db3` | 条目行分隔线 |
| `border.transparent` | `borderTransparent` | `#ffffff00` | `#00000000` | 无边框按钮的占位边框，避免 hover 时跳版 |

### 交互强调

| Primer 名 | QML 属性 | 浅色 | 深色 | 用在哪一处 |
|---|---|---|---|---|
| `accent.fg` | `accentFg` | `#0969da` | `#4493f8` | 焦点环、链接、选中 tab 的文字 |
| `accent.emphasis` | `accentEmphasis` | `#0969da` | `#1f6feb` | 主按钮底、选中行左侧强调条 |
| `accent.muted` | `accentMuted` | `#ddf4ff` | `#388bfd1a` | 选中行底色 |

### 状态色

| Primer 名 | QML 属性 | 浅色 | 深色 | 用在哪一处 |
|---|---|---|---|---|
| `success.fg` | `successFg` | `#1a7f37` | `#3fb950` | 「后端可用」「代理运行中」的文字与图标 |
| `success.muted` | `successMuted` | `#dafbe1` | `#2ea04326` | 上述状态芯片的底 |
| `danger.fg` | `dangerFg` | `#d1242f` | `#f85149` | 失败原因、删除动作 |
| `danger.muted` | `dangerMuted` | `#ffebe9` | `#f851491a` | 失败行的底 |
| `severe.fg` | `severeFg` | `#bc4c00` | `#db6d28` | 登录态过期、环境检测缺项 |
| `severe.muted` | `severeMuted` | `#fff1e5` | `#db6d281a` | 上述提示条的底 |
| `attention.fg` | `attentionFg` | `#9a6700` | `#d29922` | 带水印产物、需人工确认的警告 |
| `done.fg` | `doneFg` | `#8250df` | `#ab7df8` | 「无水印」徽章的文字 |
| `done.muted` | `doneMuted` | `#fbefff` | `#ab7df826` | 「无水印」徽章的底 |
| `neutral.emphasis` | `neutralEmphasis` | `#59636e` | `#656c76` | 「已处理」徽章的底 |
| `neutral.muted` | `neutralMuted` | `#818b981f` | `#656c7633` | 骨架行灰块、次要徽章底 |

### 按钮态（取自 Primer 组件 token）

| Primer 名 | QML 属性 | 浅色 | 深色 |
|---|---|---|---|
| `button-default-bgColor-rest` | `buttonDefaultBg` | `#f6f8fa` | `#212830` |
| `button-default-bgColor-hover` | `buttonDefaultBgHover` | `#eff2f5` | `#262c36` |
| `button-default-bgColor-active` | `buttonDefaultBgActive` | `#e6eaef` | `#2a313c` |
| `button-default-fgColor-rest` | `buttonDefaultFg` | `#25292e` | `#f0f6fc` |
| `button-default-borderColor-rest` | `buttonDefaultBorder` | `#d1d9e0` | `#3d444d` |
| `button-invisible-bgColor-hover` | `buttonInvisibleBgHover` | `#818b981a` | `#656c7633` |
| `button-invisible-bgColor-active` | `buttonInvisibleBgActive` | `#818b9826` | `#656c7640` |

### 偏离与新增

- **`[本项目偏离]` 主按钮不用 Primer 的 `button-primary-*`。** Primer 的主按钮是绿的（`#1f883d` / `#238636`，即 GitHub 的 merge 按钮色），与 `success.fg` 同色系。若照搬，同一屏上"下载"按钮的绿和"后端可用"的绿会互相抢注意力，状态语义被稀释。本项目的 `buttonPrimary*` 一律由 `accent.emphasis` 派生，不取 Primer 原值：浅色 hover/active 用 `Qt.darker` 加深；**深色 hover/active 是显式 token `#3a80ed` / `#508fef`（向白的固定比例混合），不用 `Qt.lighter`**——lighter 走 HSV，V 一封顶就掉饱和，票 10 首版的 1.25/1.4 把按压底冲成 `#6ca5ff`/`#ff9f9b`，白字只剩 2.48/1.97:1，比 rest 还糊。disabled 降 `fg.disabled`。
- **`[本项目偏离]` `buttonDanger*` 同理，由 `danger.fg` 派生**（填充型，字色 `fg.onEmphasis`）。禁用态一律降到 `fg.disabled`：填充型换底、字留 `fg.onEmphasis`（灰字压灰底等于没字）；非填充型只换字色。
- **`[本项目新增]` `row.hover` / `rowHover`**：浅 `#818b981a`、深 `#656c7633`。与 Primer 的 `button-invisible-bgColor-hover` 同值，单独立名是为了条目行不借用按钮的语义。
- **`[本项目新增]` `thumbnail.scrim` / `thumbnailScrim`**：浅 `#00000099`、深 `#000000b3`。缩略图上时长角标的底与下沿进度条的衬底。Primer 没有图片遮罩类 token。
- **`[本项目新增]` `overlay.backdrop` / `overlayBackdrop`**：与 `thumbnail.scrim` 同值（浅 `#00000099`、深 `#000000b3`），模态对话框背后那一层。Primer 的 `overlayColor-backdrop` 定契约时取不到，按已实测的同族黑遮罩值定；与缩略图遮罩同值不是偷懒——两者都是"压在内容上的黑遮罩"，深浅两档已经验过对比度。
- GitHub 品牌绿 `#0FBF3E` **不进功能色**，只出现在应用图标、标题栏与空态插画的品牌位。品牌灰阶（`#F2F5F3` 等）带绿相，是营销用色，不作 UI 中性色。

## 字体

| 用途 | 字体族 |
|---|---|
| UI 与拉丁数字 | `Segoe UI Variable` |
| 中文 | `Microsoft YaHei UI`（应用默认字体的第二族，在 C++ 侧给） |
| 路径与命令 | `Cascadia Mono` |
| 图标 | `Segoe Fluent Icons` |

全部 Windows 自带，不打包字体。

- **UI 族原写 `Segoe UI Variable Text`，那是可变字体的实例名，Qt 6.8 匹配不到**（静默掉 Tahoma）；总族名 `Segoe UI Variable` 能匹配，实体档齐全（Light / 350 / Regular / SemiBold / Bold / Black，600 拿到真 SemiBold）。
- **QML 的 font 只有单值 `family`**：没有 `families`，逗号回退列表实测无效（整串当一个族名，匹配不到就掉 Tahoma）。多族列表只能在 C++ 侧给：`src/app/fontsetup.cpp` 把应用默认字体设成 `[Segoe UI Variable, Microsoft YaHei UI]`，QML 一律**不写** `font.family`、靠继承拿。
- **不这么做中文就掉宋体**：Qt 对 Han 的系统回退是 `SimSun`，`contextFontMerging` 与 `styleHint` 都改不了它（均实测）。首版按"中文靠系统回退"实现，界面上的中文于是全是宋体，2026-11-05 由 glyph run 实测（把文本排一遍看每个 run 的 rawFont）抓出。断言两条：`tst_uifont`（C++ 排文本，锁拉丁在 UI 族、Han 在雅黑）、`tst_visualfoundation.qml`（继承默认字体的文本主族必须是 UI 族）。
- **等宽行里的中文仍是宋体，已知且接受**：设了单族 `Cascadia Mono` 就丢了多族列表，中文走 Han 回退。QML 给不了"等宽 + 中文族"的组合，要修得把每个等宽文本拆成两个 Text。同理，"有时等宽、有时 UI 族"的文本（Main.qml 的 yt-dlp 行、BackendStatusCard 的 detail）已经拆成两个 Text 各设各的可见性。
- **族缺失直接报错退出，不做回退**：Qt 匹配不到族名时静默换族，整界面掉 Tahoma、图标变豆腐块，而画面上看不出原因。Theme 启动时用隐藏 Text 的 `fontInfo.family` 体检，缺哪个族就报哪个族。Win10 没有 Segoe Fluent Icons，要跑就装。
- **字号五档**：12 / 14 / 16 / 20 / 24 px。12 给元数据行与徽章，14 给条目标题与正文，16 给分组标题，20 给设置页区块标题，24 只给空态与关于页标题。**不设 13 档**——多一档就会让每票重猜"这行 12 还是 13"。
- **字重两档**：400 与 600。中文文本不用 700：Windows 中文字族实体字重比拉丁少，缺字重时 Qt 做合成粗体，12–14px 中文会糊。**强调优先靠颜色差（`fg.default` vs `fg.muted`）和 600，不靠更粗。** 实测 `Microsoft YaHei UI` 实体档只有 290 / 400 / 700：请求 600 匹配到实体 Bold（不是合成，不糊），请求 500 才触发合成——所以不取 400 与 600 之间的档。
- **一律用 `font.pixelSize`，不用 `pointSize`。** `pointSize` 依赖 logicalDPI，同一份 UI 会随缩放漂；`pixelSize` 本就是设备无关像素。
- 数字列（时长、大小、速度）开 `font.features: { "tnum": 1 }`，否则行间左右晃。
- 中英混排设 `font.contextFontMerging: true`（Qt 6.8 起）。
- 行高用 `lineHeightMode: Text.FixedHeight` 配固定像素值，五档 **16 / 20 / 24 / 28 / 32** 对应字号五档。不用比例行高：YaHei 的 win metrics 偏大会白吞行高（实测 14px 字默认行高 18，开 `font.preferTypoLineMetrics` 后 15）。

## 间距、圆角、边框、阴影、动效

**间距 `space.1..6` = 4 / 8 / 12 / 16 / 24 / 32 px。** 所有 padding 与 spacing 只取这六档，10px、14px、20px 这类魔法数字不进 QML 文件。

**控件高度统一 32px**（= 工具条按钮命中区下限）；图标按钮命中区下限 24×24——视觉尺寸可以更小，命中区不许缩。

**控件尺寸档**（票 10 落地，跨票不变）：TextField / ComboBox / ProgressBar 的隐式宽 200；勾选框方块 16；进度条轨道 4；滚动条 16（含 4px 内边距，滑块 8）；半选横杠 2；tab 指示条 2（票 03）。

**圆角四档**：`radius.sm`=4（徽章、输入框内小元素、**缩略图固定用这一档**）、`radius.md`=6（按钮、Card）、`radius.lg`=8（对话框、弹出面板）、`radius.full`（状态圆点）。16:9 小图用 8px 圆角会啃掉一圈画面。

**边框统一 1px。** 焦点环是 2px 描边 + 2px 外偏移，颜色 `accent.fg`。**绝不靠"聚焦时把边框加粗"表达焦点**——会在 Tab 导航时让内容抖动，搜索框加粗边框还会顶歪同行布局。

**分层不出阴影，两个主题都是。** 本节约定原为"阴影三档仅浅色、渲染走 `QtQuick.Effects` 的 `MultiEffect`"；票 10 实测 MultiEffect 的阴影在本机（Windows + D3D11）三种文档配置下都画不出来：`anchors.fill` 钉死尺寸时阴影被裁没（`autoPaddingEnabled` 要按 `blurMax` 自己撑 item，和 anchors 打架），手工 `paddingRect` 出一圈硬边，`anchors.centerIn` 交给 autoPadding 则整圈不画。按本票验收项给的退路降级：**层级一律靠 1px `border.default` 与 `canvas` 亮度差**（Primer 深色 floating 阴影本来也只是 1px 的 `#3d444d` 描边）。要恢复真阴影，先修通 MultiEffect 或换渲染路径，再回改这一节。坏的是阴影不是 MultiEffect 本身：票 02 的缩略图圆角走 `maskEnabled` + `maskSource`，同机实测画得出来。

**动效**：`duration.fast`=120ms（悬停、按压、焦点环、勾形、菜单高亮）、`base`=180ms（展开、tab 切换、按压回弹）、`slow`=240ms（对话框与设置页进出）；缓动统一 `cubic-bezier(0.2, 0, 0, 1)`。缩放两档，**数值按像素位移定、不按百分比定**：`press.scale`=0.96（按压）、`dialog.enterScale`=0.98（对话框进场起点）。四条硬规则：

- 只对 `opacity` 与 `transform` 做动画，**不对 `width` / `height` / `anchors` 做**——对布局属性做补间会触发重排，百条规模的列表上直接掉帧。
- **不给 `color` 做补间**：底色画 rest 色，上面叠一层目标色动它的 `opacity`。叠加层是本仓既有的唯一做法（`ControlSurface`），菜单项与下拉项曾绕开它直接换 `color`，是全仓唯一两处不一致。
- **进度数值不做补间**，后端推多快就显多快。做动画会让速度读数永远滞后于真实进度，而票 02 的验收项是进度反馈可信。
- **高亮的位置不补间，只补它的显形**：ComboBox 下拉的 `highlightMoveDuration` 保持 0（补间会让"点哪一项"和"高亮哪一项"对不上），但被悬停那一行自己的叠加层淡入淡出。

**哪些控件动什么**（2026-11-04 动效探针实测回写，探针在 `prototype/motion-press-feedback` 分支）：

- **按压只缩 `contentItem` 与 `background` 两个子项到 `press.scale`，Control 自身几何不动**，只给 Button 与 IconButton。探针实测整控件 `scale` 会让命中区跟着变换收缩（0.98 档左右各让 0.52px、上下各 0.32px；0.97 档 0.78 / 0.48px），最外圈那不到半像素的点击会被吞；只缩子项时 Control 的 `scale` 恒为 1，命中区与悬停区零变化。**取值按像素位移定**：感知阈值是像素不是百分比，400px 宽的对话框缩 2% 是 8px 位移、看得见，32px 高的按钮缩 2% 只有 0.64px、看不见——首版按钮取 0.98 就是这么变成"感觉没有动画"的，改 0.96（52×32 → 约 49.9×30.7，1.3px 位移）才过阈值。同一理由，探针第一版按住 `down` 430ms 定格局部是错的量法：真人一次点击只按约 90ms，补间能不能在 90ms 内走到头才是"看得见"的判据，`cubic-bezier(0.2, 0, 0, 1)` 前载，90ms 时已走完约九成，所以 `fast`=120 的按下时长够用、不必加第四档。按下走 `fast`、回弹走 `base` 的不对称时序。TextField / CheckBox / ComboBox / TabButton / 条目行一律不缩：文本框点一下不该缩，16px 勾选方块与 tab 指示条各有各的动效，叠上去就打架。
- **焦点环与勾选形淡入 `fast`**，与同一块底上的悬停层同一条时间轴。原实现里环是硬切、勾走 `visible` 直切：Tab 导航时环"啪"地出现，而鼠标路径是渐变的，同一个组件两条时间轴。淡入一律动 `opacity`，**不加 `visible: opacity > 0` 门闩**——那条绑定实测不跟着 `opacity` 重算，会把整层（连焦点环）留在 `visible=false`，`ControlSurface` 的注释记着这个坑。
- **菜单项与下拉项的高亮走叠加层淡入 `fast`**。选中态（`accent.muted`）是持久底色不是瞬时态，留在底上、不进叠加层。
- **对话框进出走 `slow`**：遮罩与面板 `opacity` 0→1，面板再叠一条 `scale` 从 `dialog.enterScale` 到 1，退场反向。探针静帧里 0.96 的进场起点会让 12px 次要文字明显软化、0.98 几乎看不出，所以取 0.98。这一条同时激活 `slow` 档——它此前只有 Theme 里的定义与一条断言，零个控件用。
- **菜单与下拉的弹层进出走 `base`，只做 `opacity`，不做 `scale`**。弹出层一出现就是瞄准目标，把命中几何放进补间里等于让用户瞄一个正在动的靶；对话框敢缩是因为它大（400px 缩 2% 是 8px 位移）且没人会在进场那 240ms 里瞄它的按钮。弹层的 opacity 淡入足以读出动效——整块面板的显隐比 1px 的缩放显眼得多。
- **设置页进出是推入/推出，走 `slow`**：整页不透明，从右边缘平移进出（`transform: Translate`，不动 `x` 以外的几何），主区反向让 `space.6` 做视差。两页都不透明，所以不做交叉淡入——大幅面交叉淡入的中段是两页文字叠在一起的重影。设置页因此必须自己 owning 整幅 `canvas.default` 底：它过去靠主区 `visible: false` 藏着，透明缝隙没人看得见；主区留在底下当视差层之后，每一道缝隙都会把主区漏上来（真窗口抓到过）。换页期间主区 `enabled: false`：推着的那一页才是靶。仍然不用 Loader / StackView（屏幕骨架 6 的理由：设置页里有在飞的下载进度与环境探针，重建会打断）。

**不做**：悬停的位移与缩放（鼠标扫过一排按钮会连串抖）；列表增删的进出 Transition（百条规模再加布局重排）；除不确定态进度脉冲外的任何无限循环动效（那是加载语义，不是装饰）；第四档时长与第二条缓动曲线。

**补间引擎是 `NumberAnimation`，不换 `Animator`。** `Animator` 直接在 scene graph 上跑、官方文档原话"UI 线程被堵住时也照动"，听起来对本程序有利（要拉 yt-dlp / ffmpeg 子进程）；但同一页写着动画期间 QML 属性不更新、结束才写回，而本文件对应的契约测试是靠当场读 `overlay.opacity` / `ring.opacity` 断言的，换引擎等于把契约测试的时序模型整个推翻，换来的收益是零——子进程走 QProcess 是异步的，GUI 线程没有已知阻塞点，也没观察到掉帧。真有一天下载路径堵住 GUI 线程，只把掉帧那一处换成 `OpacityAnimator` / `ScaleAnimator`，不预先换。

## 条目行的密度

单档，不做"舒适 / 紧凑"开关——双密度会让行内每个组件出两套布局，票 02/03/05 每票重问一遍紧凑档下怎么摆。

基准：行高 64px，缩略图 96×54（16:9）。票 02 第一屏落地后在真窗口校准过一次（2026-10-25）：数值维持原样，
54px 的图在 64px 行里上下各留 5px，标题 20px 行高加元数据 16px 行高居中放下不挤；阶梯不变。

- 勾选框在最左，命中区 24、方块 16，悬停或已勾选才显形，**未勾选时留白占位**，否则行的左边界会跳。
  占位自左 space2 起、宽 40（命中区 24 + 两侧各 space2），缩略图左边界因此是 space2 + 40；
  不可勾的行（库条目、排队与下载中）也只留这段空白（票 05）。
- 出处徽章**不跟在标题文字后**（会随标题长短漂移）。徽章簇（已处理 + 数值列 + 出处）与行尾动作
  同一带、按行高垂直居中、钉在最右；文字列（标题、作者）左对齐、止于徽章簇。
  数值列固定列宽，行与行之间对齐。
- 进度压在缩略图下沿，3px overlay。下载中时行右侧动作区临时换成速度文字，不同屏同时出现"播放/打开位置"和"正在下载"两套动作。
- 已处理 = 整行降到 `fg.muted` + 一个 12px 徽章。不划线（12px 中文划掉会糊成一条线）、不加边框。
  已处理的行不可勾：批量只作用于还没入库的条目，勾一条库条目再批量下载等于悄悄给同一条内容
  生出第二个版本（票 05 与用户确认）。
- 排队是一态（票 05）：行尾那颗主按钮换成禁用的「排队中…」，位置与尺寸不动
  （与失败换「重试」同一条规则），第一条进度到达即换成下载中。批量有并发上限，
  「点了下载」与「真在动」之间隔着这一段，界面上不装作没有。
- 失败是一态，不是「停在下载中」（票 02 留下的坑，票 04 补上）：整行降到 `danger.muted` 底，
  失败原因占第三行（12px 字 / 16px 行高，三行合计 52px 仍在 64px 行高里，行高与密度档都不变），
  行尾按钮换成「重试」。原因是适配器翻译好的两句话，行上原样显示，不拼后端原文。

## 屏幕骨架

对标 4K Video Downloader+ 的信息架构，但八处明确表态：

1. **粘贴入口是常驻输入框**，不是"读取剪贴板"的按钮。输入框能就地校验、清空、改一个字符重试。**v0.1 一次只吃一条 URL**——一条链接解析出一批条目是批量，不是多链接。
2. **后端覆盖入口不进工具条**，挂在条目行最右端「出处」那一格上就地展开下拉：还没下载时那一格显示路由表选定的后端（可点、带下拉箭头，候选少于两个时不可点），下载完成后原地换成既成事实（不可点）。原写「挂在条目组头部」：票 03 把解析结果与库条目合成了一张通栏列表、没有组头部，而新解析的行排在库条目之后，组头部会插在列表中间；票 04 按本条落地并回写。工具条常驻后端选择器，等于在用户还没粘贴时就问他要用哪个后端，违反 spec"用户不再需要知道任何一个后端的存在，除非他主动想覆盖"。
3. **不做菜单栏**。v0.1 的动作量撑不起一个有意义的菜单，Windows 上的 MenuBar 观感与 ADR-0004 的"更现代"正面冲突。
4. **不做右侧栏**。没有内置浏览器，下载中的条目就在库列表里，不存在第二个常驻列表。
5. **列表通栏**，不学参考图的居中列。横向空间直接换成"标题少截断几个字"，且居中列在窗口缩到 900px 时会先崩。超宽屏上的扫读问题用"元数据按固定列位右对齐"缓解，不靠居中。
6. **设置页整窗替换主区**（tabs 隐藏、左上出现返回），不做弹层。票 07 的三张状态卡 + 库目录 + yt-dlp 路径 + 主题三态 + 路由默认表塞进弹层会变成滚动套滚动。
7. **微信代理状态是工具条右端的常驻芯片**（运行中 / 已停止，配色 `success` / `severe`），点进落到设置页的微信状态卡。系统代理会被别的程序改掉，不常驻可见这条承诺立不住。票 08 落地时补了两档：`启动中…`（`accent`）与 `启动失败`（`danger`）——起代理要几秒且可能夹着一次管理员确认，那几秒芯片若还停在"已停止"就是在撒谎；失败是一态不是"停在已停止"，与条目行失败态同一个道理。芯片点进设置页后直接滚到微信那张卡，不让用户自己找。
8. **标题栏用 Windows 原生的**，不自绘。Win11 免费给圆角与 Mica；自绘要自己处理拖拽、双击最大化、Aero Snap 和 DPI。

## 状态与反馈

1. **回退不单独标。** 票 04 的回退只如实更新出处徽章（后端名、是否无水印），不加"已回退"字样。回退是内部过程，用户关心的后果——带水印——徽章已经说了。
2. **反馈三级，尽量不用 toast。** 用户能就地修复的走内联（行上的失败原因 + 重试、状态卡里的登录态过期 + 修复入口）；需要确认的走对话框（删除、提权）；只有跨窗口的异步完成走 toast。toast 不点就走，而"可读原因 + 一键重试"必须留在原地。
3. **加载态两种**：列表用骨架行（灰块形态），解析中显示 3–5 行骨架加一行"正在解析…"；单点操作用按钮内联 loading——文字换成进行时、按钮禁用，**不换图标位置**。
4. **缺字段整段省略，不显示"未知"。** 分隔符 `·` 只在两侧都有值时存在。与票 03"缺少 sidecar 的文件不做猜测"同源。
5. **取消不是失败。** 取消后条目回到未下载态，不标红、不写失败原因。数据模型上它很可能和"任务结束"走同一分支，实现时要显式区分。
6. **文案格式定死**：`<出了什么>。<你可以怎么办>`，两句封顶。禁止贴后端 stderr、禁止错误代码。失败原因的翻译归适配器，界面只消费翻译结果。
7. **不做网络状态检测。** 断网就让后端失败、走内联失败路径。v0.1 没能力判断"是网络问题还是风控问题"，装作能判断比不判断更糟。

## 组件清单与归属

`OctoGrab.UI` 是独立 QML 模块（不是相对路径目录），供票 02/03/05/06/07 共同 import。

**基础层**（对 Basic style 的 visual 覆写，无领域知识）：Button（primary / default / ghost / danger 四种角色变体）、IconButton、TextField、ComboBox、CheckBox、ProgressBar、TabBar、Menu、Dialog、ToolTip、ScrollBar、Card。

**基础层内部件（不是控件，不给票面直接用）**：`ControlSurface`（标准底：1px 边框 + 圆角 + 悬停/按压叠加层 + 焦点环）与 `FocusRing`（2px 描边 + 2px 外偏移）。基础层控件的背景一律用 `ControlSurface`——焦点环跟着底走，忘画环和忘画底是同一件事，而后者一眼就看得见。**弹出层的容器底除外**（ComboBox 的下拉层、Menu）：那两层没有悬停/按压/焦点语义，是裸的 1px `border.default` + `canvas.default` 矩形，套 ControlSurface 会多出一层永远不亮的叠加层。`TabButton` 是 `TabBar` 的按钮部分（票 03），同属内部件：票面要 tab 就写 `TabBar` 里放 `TabButton`，不单独拿 `TabButton` 当普通按钮用。`MenuItem` 是 `Menu` 的条目部分（票 04），同属内部件：票面要菜单就写 `Menu` 里放 `MenuItem`。

**ComboBox 只支持选择型**：`editable` 走不通（Basic 的可编辑 contentItem 是 `T.TextField` 加 palette 配色，与 Theme 是两套来源）。要可编辑输入用 TextField。

**ComboBox 弹层贴不下时翻到控件上方**（票 06）：设置页最后一节的下拉贴着窗口底边，照原样贴下面会被裁成一条、一项都点不到。判据是控件底边在窗口里的位置加弹层高度放不放得下；放得下就照原样贴下面。下拉项可以逐项灰掉（`disabledItems`）并在项后面跟一段次要文字（`detailTexts`，12px）：票 06 的档位下拉用它就地说明"这一档为什么点不动"，灰掉的项鼠标点不动、键盘那一路仍可能递上来，调用方要自己拒绝一次。

**领域层**：

| 组件 | 内容 | 归属票 |
|---|---|---|
| `EntryRow` | 勾选框 + 缩略图 + 标题 + 元数据 + 出处徽章 + 悬停动作 | 02 建，03/04/05 扩展 |
| `Thumbnail` | 异步加载 + 占位骨架 + 下沿 3px 进度 overlay | 02 |
| `ProvenanceBadge` | 后端名 + 是否无水印；未入库时可点、就地展开覆盖下拉 | 02 建，04 扩展 |
| `EmptyState` | 空库 / 空搜索结果 / 解析失败三种文案 | 03 |
| `SelectionBar` | 批量勾选后的全选与操作条 | 05 |
| `TierSelect` | 档位下拉 + 可用性 + 灰态原因提示 | 06 |
| `BackendStatusCard` | 版本 / 可用性 / 登录态 / 修复入口 | 07 建，08 扩展（微信卡加代理起停一行），06 扩展（微信卡加档位说明一行） |
| `ProxyChip` | 代理运行状态常驻芯片 | 08 |

**规则：组件只能由它归属的那张票首次创建。** 别的票要用但还没建，就在自己票里加一条验收项，不提前建、也不复制一份局部改改。`EntryRow` 标"02 建、03/05 扩展"的意思是：02 不需要搜索与删除动作，但必须把动作槽位留出来，而不是等 03 重造整行。

**批量**：勾选的条目一次交给服务层，服务层排队、同时在飞的最多三条（票 05）。
「下载所选」取工具条上那两个下拉（类型 / 档位）——批量不是另一套参数，是同一个选择用在一批上。
批量操作条（`SelectionBar`）出现在分类 tabs 与列表之间，有可勾的行才出现；
全选那颗勾选框是三态的，管的是**当前可见**的行，而「下载所选」下的是全部勾选行
（勾选跨分类与搜索保留，不悄悄丢）。

微信代理起停用 **Button 不用 Switch**：Switch 承诺"点了就翻"，而起停要过提权确认、可能失败、状态还不完全由我们掌控（系统代理可被别的程序改）。用 Button 表达动作，用 `ProxyChip` 表达状态。

## 图标

- UI 单色图标走系统图标字体 `Segoe Fluent Icons`，可随 `Theme` 着色、可缩放、零新依赖。原写"回退列表 `"Segoe Fluent Icons", "Segoe MDL2 Assets"`"：QML 的 font 没有 families，逗号列表实测无效，回退做不了；本程序对字体族不做回退（见「字体」一节），Win10 要跑就装 Fluent Icons。
- 品牌标识与状态图形自绘 SVG 打进 qrc（Qt 自带 SVG 图像格式插件，`windeployqt` 会自动带上）。
- **不打包第三方图标集**（Lucide / Tabler / Font Awesome）：AGENTS.md 规定不新增依赖，票 02–09 没有一票要求图标库。
- **不要用 `AbstractButton.icon` 的 `icon.name`**：它走 `QIcon::fromTheme`，依赖 freedesktop 图标主题，Windows 上默认没有，结果是图标静默变空白、按钮只剩内边距。图标一律用 `Label` + 字形码点，作为 `contentItem` 的一部分自己摆。
- 图标码点清单（Segoe Fluent Icons 与 Segoe MDL2 Assets 两族都收这些码点，回退只换字形风格不换码点）：已用 `E70D` 下拉箭头、`E73E` 勾、`E768` 播放、`E74D` 删除、`E838` 文件夹（后三个票 03 的行尾动作）、`E713` 设置（票 07 工具条右端的设置入口）、`E7BA` 警告（票 07 状态卡上环境检测的缺项标记）；候选 `E711` 关闭/清除、`E71B` 链接、`E946` 信息。**码点要验字形，不是验覆盖**：初版把播放写成 `E72C`（刷新）、设置写成 `E777`（逆时针环形箭头）、警告写成 `E9CE`（圆圈问号）、链接候选写成 `E8CB`（上下箭头）——这四个码点两族字体都收、都不报缺字形，画出来却全不是想要的东西；播放在票 03 的真窗口被人眼抓到，其余三个到 2026-11-05 才由两族字体栅格化比对抓出。已用码点钉死在 `tst_visualfoundation.qml` 的 `test_icon_codepoints_match_contract`，样张页另把设置与警告两颗单独摆进人审图。平台标识一律用文字（YouTube / 抖音 / 视频号），不做平台 logo——参考图的频道名也是文字，且省掉商标问题。

## 无障碍

进契约的四条（实现时顺路就对，不需额外工程量）：

- **焦点可见**：2px 焦点环 + 2px 外偏移，`accent.fg`。这是 Tab 导航的前提，不是加分项。
- **键盘可达**：所有动作能从键盘触发。行悬停才显形的动作，**键盘聚焦到该行时必须常驻显形**，不能依赖 hover。加速键：`Ctrl+V` 聚焦粘贴框、`Ctrl+F` 聚焦搜索、`Ctrl+,` 打开设置。
- **命中区下限**：图标按钮 24×24，工具条按钮 32×32。视觉尺寸可小于命中区（16px 图标 + 内边距撑到 24），命中区不许缩。
- **对比度下限**：12px 文本不低于 4.5:1。元数据行用 `fg.muted`，**不得再往浅走**。填充按钮另记一档：白字（`fg.onEmphasis`）在静置/悬停/按压三态都不低于 3:1，由 `tst_visualfoundation.qml` 的 `test_filled_button_contrast_floor` 盯着；深色 danger 的 rest 是 3.33:1，是这一档里最紧的一格，再提亮就出档。

## Out of Scope

- **减少动画**（尊重 Windows"动画效果"开关）：推到 v0.2。
- **屏幕阅读器语义**（`Accessible.role` / `Accessible.name` 的完整声明，尤其列表的表格语义）：推到 v0.2。
- 密度开关（舒适 / 紧凑）。
- 右侧栏、菜单栏、内置浏览器。
- 网络状态检测与离线提示。
- 多链接一次粘贴。
- 非 Windows 平台的字体与图标回退（首期仅 Windows）。

后两条无障碍项推出去的理由：v0.1 的完成定义是"五个闭环人工验收"，没有任何一票带无障碍验收项。把没人验收的规矩写进契约，它就是一条一定会腐烂的假规则。

## 待实测

当前没有挂着未实测的项。

字重档位、图标码点、MultiEffect 阴影三项已在票 10 实测回写，分别见「字体」「图标」「间距、圆角、边框、阴影、动效」三节；
条目行基准值已在票 02 第一屏落地时校准，见「条目行的密度」。
