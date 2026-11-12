# 19 — 保存位置可点：主窗与解析窗工具条直接换库目录

**What to build:** 把主窗工具条与解析窗工具条上「保存位置」那行只读路径变成可点的编辑入口：
点击弹目录选择框（与设置页「换目录…」同一个 FolderDialog 语义），改同一份全局状态
（QSettings `library/directory`），两处显示与设置页同步刷新。设置页入口保留不动。
「文件没跟着搬」提示按入口路由：工具条 / 解析窗改 → 主窗 notice 通道（accent 色）；
设置页改 → 维持设置页通道现状。ADR-0011「保存位置只读、改库目录是设置页的事」条款随本票修订。

**Blocked by:** 无（01–18 已收口，本票是后补的交互票）

**Status:** done

- [x] 主窗工具条「保存位置」路径可点：点击弹目录选择框，选定后走既有
      `AppSession::setLibraryDirectory` 缝（不搬文件、重建索引、持久化照旧），
      取消对话框 = 无事发生；设置页「换目录…」保留、行为不变
- [x] 解析窗工具条「保存位置」同样可点：同一个对话框语义、同一份全局状态，
      任一侧改、主窗 / 解析窗 / 设置页三处显示同步刷新
- [x] affordance（ui.md 链接语义与无障碍契约）：悬停文字变 `accent.fg` + 手型光标；
      tooltip「点击更换保存目录」；键盘可聚焦、聚焦有焦点环、Enter / 空格打开对话框；
      等宽字体与中间省略（ElideMiddle）不变；不另加「换目录…」按钮（工具条右端宽度已紧）
- [x] 提示按入口路由：工具条 / 解析窗改目录 → 同一句「库目录换好了，媒体文件没有跟着搬。
      旧目录里的条目要在原地找。」走主窗 notice 通道、accent 色（信息级不是危险）；
      设置页改 → 维持 `settingsNotice` 现状；文案一处（C++），不为入口各写一句
- [x] ADR-0011 修订「保存位置只读显示一行，改库目录是设置页的事」措辞（只读条款被本票推翻，
      「批量不是另一套参数」契约不破——多一个编辑入口、仍是同一份全局状态）；
      ui.md 屏幕骨架与组件表随改（主窗 / 解析窗工具条的保存位置条目、ResolveWindow 行）
- [x] 不立新 ADR（可逆、不意外、无真 trade-off）；CONTEXT.md 不动
      （正典词「库目录」已有，「保存位置」只是 UI 标签）
- [x] 明确不做：搬文件、目录可写性校验、换目录时机限制（下载中换目录沿用既有缝，
      与设置页改完全一致）、新 QSettings 键、工具条布局自定义
- [x] 测试：服务层 / AppSession 可测部分走无 GUI 测试（notice 路由判定若落在可测缝上）；
      可点路径的交互（对话框、键盘、悬停）是 app/QML 层接线，由真窗口验收兜
      （AppSession 进不了无 GUI 测试，票 16 G1 已认下的同款代价）
- [x] 全量 ctest 绿；真窗口验收浅深两主题：主窗点路径换目录（三处同步 + 主窗 accent notice）、
      解析窗点路径换目录（主窗 notice）、设置页换目录（现状不变）、取消对话框无事发生、
      键盘聚焦 + Enter 打开、悬停变色与 tooltip

## Comments

### 2026-11-11 — grilling 定案（五问 + 两个随案默认）

用户原始想法：「视频的保存位置我想做成可以自定义的，主界面的显示位置哪里也是。」
事实先行：保存位置今天已可自定义（设置页 → 媒体库 → 换目录…，QSettings `library/directory`），
主窗工具条那行是纯只读文本（Main.qml），解析窗也有一份只读显示且 ADR-0011 定过「只读」。

五案逐问定案：① 工具条路径变可点、弹目录选择框、设置页入口保留（用户要的是不进设置页
就地换目录）；② 解析窗那份跟着变可点——两个工具条是镜像关系（类型/档位已双向同步），
同一控件主窗能点解析窗不能点会被当成 bug；ADR-0011 的「只读」理由反对的是窗口独立一套参数，
不反对多一个编辑入口，措辞随修订；③ 原话后半句钉死为读法 A（显示保存位置的地方也要能点，
与 ① 同一件事），否决读法 B（工具条布局可配置——打破 ui.md 屏幕骨架契约，成本收益不成比例）；
④ affordance 整包：悬停 `accent.fg`（token 表现成的链接语义）+ 手型 + tooltip +
键盘可聚焦有焦点环 Enter/空格打开；不加按钮（工具条右端已挤着芯片/勾选框/微信芯片，
路径 fillWidth 点它不占新地方）；⑤ 提示按入口路由：工具条/解析窗 → 主窗 notice（accent），
设置页 → 现状；解析窗不新起 notice 面（非模态与主窗并排，主窗 notice 大概率在视野里，
为一条消息新起一个面不值）。

随案默认（用户确认）：文案维持一句「库目录换好了…」不改口（正典词是库目录，C++ 一处文案）；
不立新 ADR（三条标准一条不占），只修订 ADR-0011 那一句。
### 2026-11-11 — 落地记

**实现形状**：新领域组件 `SaveLocationPath`（src/ui，T.AbstractButton 底，与 ProvenanceBadge
同款可点芯片形状）住进主窗与解析窗工具条，替掉两处只读 MetaLabel；组件自带 FolderDialog，
选定后走 `AppSession::setLibraryDirectory(path, false)`。基础层 `ToolTip` 同票首建
（ui.md 清单里早有它、一直没人建；弹出层底 1px border.default + canvas.default + radiusLg，
不套 ControlSurface，进出 base 档 opacity）。notice 路由落在 AppSession：
`setLibraryDirectory` 加 `fromSettingsPage` 参数，同一句文案按入口分发到
`setSettingsNotice`（设置页）或 `setNotice(msg, "accent")`（主窗）。设置页调用点传 true。
文档：ADR-0011 只读条款加「票 19 修订」段、ui.md 屏幕骨架加第 12 条（十一处→十二处）、
组件表加 SaveLocationPath 行、ResolveWindow 行改「保存位置可点」、弹出层豁免名单加 ToolTip、
Main.qml 那句「ToolTip 还没建」的过时注释就地更正。

**实现期决定（与票面措辞的两处校准）**：
1. **currentFolder 预设**：组件打开对话框前把 currentFolder 指到当前库目录（与设置页 douyin 卡
   同一个做法）。code-review Spec 轴指出设置页库目录入口本身不预设——这是比镜像对象更好的一步
   （对话框停在当前目录而不是上一次随便哪里），保留并记此。
2. **Enter 缺陷（真窗口验收抓到）**：T.AbstractButton 只认空格不认回车（Qt 6.8 实测：
   聚焦路径按 Return 无反应、按 space 开对话框），而票面承诺 Enter/空格都打开。
   组件补 `Keys.onReturnPressed/onEnterPressed: clicked()`，最终二进制复验 Return 开对话框成立。
   自动化测试钉不住这条（keyClick 会真开原生对话框），归真窗口验收——与票 18 Ctrl+F 同款分工。

**code-review 两轴跑过，可执行发现均已修**：ToolTip 圆角 radiusMd→radiusLg（弹出面板档，
与 Menu/ComboBox/Dialog 同档，测试断言随改）；ToolTip 文字补 FixedHeight 行高；
进出动效 fast→base（弹出层家族规则，不另立豁免）；SaveLocationPath 的 CJK 注释改写
（contextFontMerging 改不了 Han 回退落点，等宽行中文落 SimSun 是已知且接受）；
测试补 `activeFocusOnTab` 断言（forceActiveFocus 绕过 focusPolicy，验不了 Tab 可达性）。
两条判断项保留不修：URL→path 单行两处重复（两个调用点，不提前抽象）、bool 入口参数
（两个调用点，头注释已说明）。

**测试**：tst_visualfoundation 加两条契约断言（ToolTip 弹出层底 + 行高 + Transition；
SaveLocationPath 静置/聚焦色、等宽、ElideMiddle、焦点环、activeFocusOnTab），22 条全绿；
样张页加票 19 列（静置/聚焦两态 + ToolTip 弹出层，浅深四张，人审过）；全量 ctest 12/12。
notice 路由在 AppSession（进不了无 GUI 测试），由真窗口验收兜。

**验收证据（本地夹具：http 8765 三 video 页 + 临时库目录；浅深两主题，最终二进制）**：
主窗点路径→对话框停在当前目录→选 library2→工具条/解析窗/设置页三处同步 + 主窗 accent notice；
hover 变链接色 + tooltip「点击更换保存目录」（浅深各一张）；Tab 链聚焦路径有焦点环（浅深）；
Enter 开对话框（修复后）、space 开对话框、Escape 取消无事发生（路径不变、无新 notice）；
设置页换目录→notice 留在设置页顶、主窗通道干净；解析窗（本地合集三条）点路径换目录→
主窗 notice + 主工具条同步；深色下 notice/hover/tooltip/焦点环全验；关解析窗「待挑选 3 条」
芯片照旧出现（票 18 形状无回归）。

**机器验收 limitation，如实记**：① 原生 FolderDialog 的截图坐标缓存在本会话不稳定
（unknown screenshotId），改走无障碍元素 + set_value + Tab/Return 完成选择；
② hover 注入靠 1px scroll 送达（0 delta 不移动光标）；③ 主题下拉项不在无障碍树里，
键盘 Down×2+Return 选中。均不影响结论，只记手法。

**清理账**：验证用临时注册表键 `library\directory`（用户授权）已删、`appearance\themeMode`
复原 0（跟随系统）；注册表终态与验证前快照逐字一致（diff 为空，含既有杂项键 `tier"` 未动）；
http 服务停、临时夹具目录 octograb-verify-19 删、快照文件删。用户真实媒体库只读经过
（验收全程库目录指向夹具，未碰真实库任何行）。

### 2026-11-11 — 用户验收反馈：改下拉菜单（同日二次落地）

用户真窗口跑新二进制后反馈「这也没有换保存位置的选项啊」——纯路径静置时与只读文本一模一样，
「能点」的提示全藏在 hover 里，discoverability 不够。先提常驻文件夹图标方案，用户定案「做成下拉菜单」。

**新形状**：SaveLocationPath 改下拉——路径 + 常驻下拉箭头（Theme.iconChevronDown，静置 fg.muted、
悬停/聚焦跟路径一起变 accent；箭头是「这一格能点」的常驻提示，与 ProvenanceBadge 的箭头同一条理由），
点击 / Enter / 空格就地展开 Menu（右边界对齐格子，与 ProvenanceBadge 同款定位）：
「换目录…」（开 FolderDialog，currentFolder 预设照旧）与「打开库目录」（新增
AppSession::openLibraryDirectory()，QDesktopServices 开库目录；目录还没建起来时如实报一句 notice）。
tooltip 文案随改「点击打开保存位置菜单」。notice 路由、全局状态、三处同步、设置页入口全不变。
ui.md 骨架 12 与组件表、ADR-0011 修订段措辞随改。

**测试**：tst_visualfoundation 契约改断言 pathLabel/chevron（箭头常驻 + 聚焦变色）并加
test_save_location_path_opens_menu（clicked → 菜单可见、两项、可关）；TestCase 补 visible: true +
when: windowShown——TestCase 默认把自己藏起来（when 只管跑不跑），visible 读回有效可见性，
不显式可见则箭头那条断言恒假（探针实测 testCase.visible=false 而窗口已显）。23 条全绿；
样张加菜单弹出层抓图（浅深各一，expected 30→32），人审过；全量 ctest 12/12。

**真窗口验收（临时库目录夹具，浅深两主题，最终二进制）**：箭头静置常驻可见；点击开菜单两项；
「换目录…」→ 对话框 → library2 → 工具条/设置页同步 + 主窗 accent notice；「打开库目录」→
资源管理器在 library2 打开（验后关掉）；Tab 链聚焦路径 + Return 开菜单（深色）；hover 变色 +
新 tooltip；深色菜单/箭头/notice 全验。一个焦点恢复 nuance 如实记：菜单 Escape 关闭后焦点落在
窗口而不是回到按钮（Basic Menu 的恢复行为），从按钮出发的 Tab+Return 正路不受影响。

**清理账**：临时键 library\directory 删、themeMode 复原 0；download\autoAfterResolve 核实未产生
（Return 不翻 CheckBox，只有空格翻）；注册表终态与快照逐字一致；夹具目录 octograb-verify-19b 删。

### 2026-11-11 — 用户二次反馈：标准底盒子（同日三次落地，形状定型）

下拉菜单版真窗口跑后用户仍觉「还是不够明显，能不能做的像旁边两个下拉菜单一样」——
透明底 + 箭头在工具条上仍读作「一行字」，类型/档位那两颗的盒子才是用户认得的「下拉」形状。

**定型形状**：SaveLocationPath 的 ControlSurface 换 ComboBox 同一套标准底取值
（fill buttonDefaultBg / fillHover buttonDefaultBgHover / fillActive buttonDefaultBgActive /
edge buttonDefaultBorder / cornerRadius radiusMd），左右 padding space2（箭头距右缘 space2，
与 ComboBox indicator 同位），implicitHeight controlHeight；路径字色改 buttonDefaultFg
（ComboBox 显示字同款，等宽 + ElideMiddle 保留），箭头 fgMuted；悬停走底纹提亮、
聚焦走焦点环不改字色——状态语言整体从「链接」换成「下拉」，与邻居一致。
菜单 / FolderDialog / notice 路由 / 全局状态 / 三处同步全不变。

**测试**：契约改断言标准底四件（fill/edge/1px/radiusMd）+ 字色 buttonDefaultFg + 聚焦环不改字色；
样张浅深两主题人审过（盒子与邻居同款）；全量 ctest 12/12。真窗口浅深两主题：盒子与类型/档位
并排同款、hover 底纹、菜单两项、tooltip；本轮纯视觉改动，库目录未动（真实库只读经过），
仅主题切换写 themeMode、验后复原，注册表与快照逐字一致。

**三次形状演进的账**（grilling ④ 的 affordance 整包被用户验收两次推翻，如实记）：
① 可点路径 + hover 变色 + tooltip（静置看不出可点）→ ② 下拉菜单 + 常驻箭头（透明底仍不够明显）
→ ③ 标准底盒子（用户认得的形状）。教训：discoverability 的判据是用户静置一眼认不认得，
不是 hover 之后有没有反馈；工具条上「长得像邻居」比「语义上正确」更先决。

### 2026-11-11 — 用户四次反馈：弹层照 ComboBox 弹层契约（四编）

标准底盒子版真窗口跑后用户指着开着的菜单说「这下拉菜单的样式啊，动画啊都和旁边两个下拉菜单
不一样，默认聚焦显示也不一样」。逐项比对 Menu/MenuItem 与 ComboBox 的 popup/delegate，
差异四件（动画与高亮底色本就是同一套取值：base opacity 淡入淡出、rowHover 与
buttonInvisibleBgHover 同值，不用动）：

1. 宽度/对齐：Menu 内容自适应宽 + 右边界对齐；ComboBox 弹层铺满盒子宽 + 左对齐。
2. 默认高亮：ComboBox 打开时当前项带高亮；Menu 打开时无任何高亮。
3. 翻转与边距：ComboBox 贴不下翻到上方、上下边距 space2；Menu 不翻、margins 0、overlap 1。
4. 条目文字边距：ComboBox 下拉项是 Basic.ItemDelegate（默认 padding 12）；MenuItem 是 space2=8。

**落地**：只改 SaveLocationPath 里的 Menu 实例（共享 Menu/MenuItem 不动，票 04 的出处菜单
不受影响）：width=control.width、x=0、fitsBelow 翻转判定照抄 ComboBox popup 同一段、
overlap=0、topMargin/bottomMargin=space2、onAboutToShow currentIndex=0（Menu 的 currentIndex
会点亮对应项的高亮，键盘导航同一条路；动作菜单没有「选中项」，第一项是 ComboBox 当前项
高亮的等价物）、两个 MenuItem 实例 leftPadding/rightPadding=space3。

**测试**：契约 test_save_location_path_opens_menu 扩断言弹层宽度=盒子宽、x=0、overlap=0、
上下边距 space2、条目 leftPadding=space3、打开后 currentIndex=0 且第一项 highlighted；
y 的翻转断言放在打开之后（Popup 的 x/y 关闭时不生效，实测关闭态恒 0）。23 条全绿、
全量 ctest 12/12；样张 ticket19-menu 浅深重抓人审过（铺满盒子宽 + 第一项默认高亮）。

**真窗口验收**（浅深两主题）：浅色点开弹层铺满盒子宽、左对齐、第一项默认高亮；鼠标移第二项
高亮跟随（只亮一行，与下拉同款）；Tab+Return 开菜单焦点落第一项且带高亮；Return 触发
「换目录…」→ 原生目录对话框地址栏预设 Videos > OctoGrab（currentFolder 预设照旧），Escape
取消主窗无 notice；「打开库目录」→ 资源管理器开在真实库目录（只读经过，验后关掉）；
解析窗（夹具三条批次）镜像弹层同款；深色弹层面板/高亮/边同款。期间用户两次误按物理 Escape
中止自动化、一次误关主窗，均如实记、恢复后继续，非产品缺陷。

**清理账**：本轮注册表只写 themeMode（先误写 1=浅色——映射是 0 跟随系统 / 1 浅色 / 2 深色，
改 2 重验），验后复原 0；未建任何临时键（合集永远两步，自动下载开关开也不会自动入队批次，
无需动 autoAfterResolve）；注册表终态与快照逐字一致（diff 为空）；夹具目录
octograb-verify-19d 与快照临时文件删、http 服务停。

**四次形状演进的账**：③ 之后再加 ④ 弹层照 ComboBox 弹层契约。教训补一句：「长得像邻居」
不止静置的盒子，还包括展开后的弹层——用户认得的「下拉」是一整包（盒子 + 弹层 + 默认高亮），
只做一半仍会被读成「另一个控件」。
