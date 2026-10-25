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

判据：下表每一行都必须能指出界面上哪一处用它。Primer 有但本表没收的 token 一律不用——遇到缺 token 就回到这张表加一行，而不是在 QML 里写字面色值。

### 底、字、边框

| Primer 名 | QML 属性 | 浅色 | 深色 | 用在哪一处 |
|---|---|---|---|---|
| `canvas.default` | `canvasDefault` | `#ffffff` | `#0d1117` | 窗口与列表底色 |
| `canvas.subtle` | `canvasSubtle` | `#f6f8fa` | `#151b23` | 工具条、tab 栏、Card 底 |
| `canvas.inset` | `canvasInset` | `#f6f8fa` | `#010409` | 粘贴框与搜索框的内凹底 |
| `fg.default` | `fgDefault` | `#1f2328` | `#f0f6fc` | 条目标题、正文、控件文字 |
| `fg.muted` | `fgMuted` | `#59636e` | `#9198a1` | 元数据行、分组说明、图标次要态 |
| `fg.disabled` | `fgDisabled` | `#818b98` | `#656c76` | 灰掉的档位项、禁用按钮文字 |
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

### 偏离与新增

- **`[本项目偏离]` 主按钮不用 Primer 的 `button-primary-*`。** Primer 的主按钮是绿的（`#1f883d` / `#238636`，即 GitHub 的 merge 按钮色），与 `success.fg` 同色系。若照搬，同一屏上"下载"按钮的绿和"后端可用"的绿会互相抢注意力，状态语义被稀释。本项目的 `buttonPrimary*` 一律由 `accent.emphasis` 派生（hover 加深、disabled 降 `fg.disabled`），不取 Primer 原值。
- **`[本项目新增]` `row.hover` / `rowHover`**：浅 `#818b981a`、深 `#656c7633`。与 Primer 的 `button-invisible-bgColor-hover` 同值，单独立名是为了条目行不借用按钮的语义。
- **`[本项目新增]` `thumbnail.scrim` / `thumbnailScrim`**：浅 `#00000099`、深 `#000000b3`。缩略图上时长角标的底与下沿进度条的衬底。Primer 没有图片遮罩类 token。
- GitHub 品牌绿 `#0FBF3E` **不进功能色**，只出现在应用图标、标题栏与空态插画的品牌位。品牌灰阶（`#F2F5F3` 等）带绿相，是营销用色，不作 UI 中性色。

## 字体

| 用途 | 字体族 |
|---|---|
| UI 与拉丁数字 | `Segoe UI Variable Text` |
| 中文 | `Microsoft YaHei UI` |
| 路径与命令 | `Cascadia Mono` |
| 图标 | `"Segoe Fluent Icons", "Segoe MDL2 Assets"` |

全部 Windows 自带，不打包字体。

- **字号五档**：12 / 14 / 16 / 20 / 24 px。12 给元数据行与徽章，14 给条目标题与正文，16 给分组标题，20 给设置页区块标题，24 只给空态与关于页标题。**不设 13 档**——多一档就会让每票重猜"这行 12 还是 13"。
- **字重两档**：400 与 600。中文文本不用 700：Windows 中文字族实体字重比拉丁少，缺字重时 Qt 做合成粗体，12–14px 中文会糊。**强调优先靠颜色差（`fg.default` vs `fg.muted`）和 600，不靠更粗。**
- **一律用 `font.pixelSize`，不用 `pointSize`。** `pointSize` 依赖 logicalDPI，同一份 UI 会随缩放漂；`pixelSize` 本就是设备无关像素。
- 数字列（时长、大小、速度）开 `font.features: { "tnum": 1 }`，否则行间左右晃。
- 中英混排设 `font.contextFontMerging: true`（Qt 6.8 起）。
- 行高用 `lineHeightMode: Text.FixedHeight` 配固定像素值，必要时试 `font.preferTypoLineMetrics`（6.8 起）——YaHei 的 win metrics 偏大，比例行高会白吞行高。

## 间距、圆角、边框、阴影、动效

**间距 `space.1..6` = 4 / 8 / 12 / 16 / 24 / 32 px。** 所有 padding 与 spacing 只取这六档，10px、14px、20px 这类魔法数字不进 QML 文件。

**圆角四档**：`radius.sm`=4（徽章、输入框内小元素、**缩略图固定用这一档**）、`radius.md`=6（按钮、Card）、`radius.lg`=8（对话框、弹出面板）、`radius.full`（状态圆点）。16:9 小图用 8px 圆角会啃掉一圈画面。

**边框统一 1px。** 焦点环是 2px 描边 + 2px 外偏移，颜色 `accent.fg`。**绝不靠"聚焦时把边框加粗"表达焦点**——会在 Tab 导航时让内容抖动，搜索框加粗边框还会顶歪同行布局。

**阴影三档，仅浅色主题**：静置 Card / 下拉菜单 / 对话框。深色主题不用阴影，改用 `border.default` + `canvas` 亮度差分层。渲染走 `QtQuick.Effects` 的 `MultiEffect`。

**动效**：`duration.fast`=120ms（悬停、按压）、`base`=180ms（展开、tab 切换）、`slow`=240ms（对话框进出）；缓动统一 `cubic-bezier(0.2, 0, 0, 1)`。两条硬规则：

- 只对 `opacity` 与 `transform` 做动画，**不对 `width` / `height` / `anchors` 做**——对布局属性做补间会触发重排，百条规模的列表上直接掉帧。
- **进度数值不做补间**，后端推多快就显多快。做动画会让速度读数永远滞后于真实进度，而票 02 的验收项是进度反馈可信。

## 条目行的密度

单档，不做"舒适 / 紧凑"开关——双密度会让行内每个组件出两套布局，票 02/03/05 每票重问一遍紧凑档下怎么摆。

基准：行高 64px，缩略图 96×54（16:9）。`[基准值，票 02 落地后校准一次；阶梯不变，数值可微调]`

- 勾选框在最左，24px 方块，悬停或已勾选才显形，**未勾选时留白占位**，否则行的左边界会跳。
- 出处徽章**不跟在标题文字后**（会随标题长短漂移），固定在元数据行最右端；元数据左对齐、徽章右对齐，两列各自对齐。
- 进度压在缩略图下沿，3px overlay。下载中时行右侧动作区临时换成速度文字，不同屏同时出现"播放/打开位置"和"正在下载"两套动作。
- 已处理 = 整行降到 `fg.muted` + 一个 12px 徽章。不划线（12px 中文划掉会糊成一条线）、不加边框。

## 屏幕骨架

对标 4K Video Downloader+ 的信息架构，但八处明确表态：

1. **粘贴入口是常驻输入框**，不是"读取剪贴板"的按钮。输入框能就地校验、清空、改一个字符重试。**v0.1 一次只吃一条 URL**——一条链接解析出一批条目是批量，不是多链接。
2. **后端覆盖入口不进工具条**，挂在条目组头部的"出处"文字上就地展开下拉。工具条常驻后端选择器，等于在用户还没粘贴时就问他要用哪个后端，违反 spec"用户不再需要知道任何一个后端的存在，除非他主动想覆盖"。
3. **不做菜单栏**。v0.1 的动作量撑不起一个有意义的菜单，Windows 上的 MenuBar 观感与 ADR-0004 的"更现代"正面冲突。
4. **不做右侧栏**。没有内置浏览器，下载中的条目就在库列表里，不存在第二个常驻列表。
5. **列表通栏**，不学参考图的居中列。横向空间直接换成"标题少截断几个字"，且居中列在窗口缩到 900px 时会先崩。超宽屏上的扫读问题用"元数据按固定列位右对齐"缓解，不靠居中。
6. **设置页整窗替换主区**（tabs 隐藏、左上出现返回），不做弹层。票 07 的三张状态卡 + 库目录 + yt-dlp 路径 + 主题三态 + 路由默认表塞进弹层会变成滚动套滚动。
7. **微信代理状态是工具条右端的常驻芯片**（运行中 / 已停止，配色 `success` / `severe`），点进落到设置页的微信状态卡。系统代理会被别的程序改掉，不常驻可见这条承诺立不住。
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

**领域层**：

| 组件 | 内容 | 归属票 |
|---|---|---|
| `EntryRow` | 勾选框 + 缩略图 + 标题 + 元数据 + 出处徽章 + 悬停动作 | 02 建，03/05 扩展 |
| `Thumbnail` | 异步加载 + 占位骨架 + 下沿 3px 进度 overlay | 02 |
| `ProvenanceBadge` | 后端名 + 是否无水印 | 02 |
| `EmptyState` | 空库 / 空搜索结果 / 解析失败三种文案 | 03 |
| `SelectionBar` | 批量勾选后的全选与操作条 | 05 |
| `TierSelect` | 档位下拉 + 可用性 + 灰态原因提示 | 06 |
| `BackendStatusCard` | 版本 / 可用性 / 登录态 / 修复入口 | 07 |
| `ProxyChip` | 代理运行状态常驻芯片 | 08 |

**规则：组件只能由它归属的那张票首次创建。** 别的票要用但还没建，就在自己票里加一条验收项，不提前建、也不复制一份局部改改。`EntryRow` 标"02 建、03/05 扩展"的意思是：02 不需要搜索与删除动作，但必须把动作槽位留出来，而不是等 03 重造整行。

微信代理起停用 **Button 不用 Switch**：Switch 承诺"点了就翻"，而起停要过提权确认、可能失败、状态还不完全由我们掌控（系统代理可被别的程序改）。用 Button 表达动作，用 `ProxyChip` 表达状态。

## 图标

- UI 单色图标走系统图标字体，字体族写回退列表 `"Segoe Fluent Icons", "Segoe MDL2 Assets"`，Qt 的字体匹配自动挑第一个存在的，Win10 用户也有图标（观感旧一点）。可随 `Theme` 着色、可缩放、零新依赖。
- 品牌标识与状态图形自绘 SVG 打进 qrc（Qt 自带 SVG 图像格式插件，`windeployqt` 会自动带上）。
- **不打包第三方图标集**（Lucide / Tabler / Font Awesome）：AGENTS.md 规定不新增依赖，票 02–09 没有一票要求图标库。
- **不要用 `AbstractButton.icon` 的 `icon.name`**：它走 `QIcon::fromTheme`，依赖 freedesktop 图标主题，Windows 上默认没有，结果是图标静默变空白、按钮只剩内边距。图标一律用 `Label` + 字形码点，作为 `contentItem` 的一部分自己摆。
- 用到的图标清单与码点表 `[待票 02 控件定型后填]`；Win10 上 MDL2 的回退观感 `[待实机确认]`。平台标识一律用文字（YouTube / 抖音 / 视频号），不做平台 logo——参考图的频道名也是文字，且省掉商标问题。

## 无障碍

进契约的四条（实现时顺路就对，不需额外工程量）：

- **焦点可见**：2px 焦点环 + 2px 外偏移，`accent.fg`。这是 Tab 导航的前提，不是加分项。
- **键盘可达**：所有动作能从键盘触发。行悬停才显形的动作，**键盘聚焦到该行时必须常驻显形**，不能依赖 hover。加速键：`Ctrl+V` 聚焦粘贴框、`Ctrl+F` 聚焦搜索、`Ctrl+,` 打开设置。
- **命中区下限**：图标按钮 24×24，工具条按钮 32×32。视觉尺寸可小于命中区（16px 图标 + 内边距撑到 24），命中区不许缩。
- **对比度下限**：12px 文本不低于 4.5:1。元数据行用 `fg.muted`，**不得再往浅走**。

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

以下不预先写值，实测后回写本文件：

- `Microsoft YaHei UI` 在 Qt 6.8 + DirectWrite 下实际可取到的实体字重档位。
- 条目行基准值（64px 行高 / 96×54 缩略图）在第一屏落地后的校准。
- 图标字形清单与码点，以及 Win10 上 Segoe MDL2 Assets 的回退观感。
- `MultiEffect` 阴影在百条规模列表上的开销；不可接受则降级为纯边框分层。
