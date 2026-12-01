# 02 — 设置页改独立分类窗口：左栏五类导航，主窗推入式设置页整体退役

**What to build:** 把主窗内整窗替换的设置页（ui.md 骨架 6）搬进独立窗口（照票 18 解析窗
先例：非模态、原生标题栏、任务栏独立一条、关即藏、开时居中于主窗），左栏五类导航
（常规 / yt-dlp / 抖音 / 微信视频号 / dtk），右 pane 顶行分类大标题 + 跨分类常驻的
「检查后端更新」+ settingsNotice 细行。主窗 `settingsVisible`、推入动画、主区视差与
`enabled` 门禁全删；代理芯片深链改「开窗 + 切微信视频号类 + 置前」；Ctrl+, 主窗幂等开 +
置前、设置窗内藏窗。基础层新增 NavItem（竖向导航行）。ui.md 骨架 6 定案随本票有意识反转。

**Blocked by:** 无（v0.2 票 01 已收口）

**Status:** done

- [x] AppSession 加设置窗状态机：`settingsWindowVisible`、分类选中态（首次默认常规）、
      `showSettingsWindow()` / `showSettingsCategory(key)`（深链）/ `hideSettingsWindow()` /
      置前信号，照解析窗 `hideResolveWindow` / `reopenResolveWindow` 的薄接线形状；
      不新增 QSettings 键（尺寸位置选中态都不持久化，注册表零新增）
- [x] 基础层 NavItem.qml：竖向导航行，ControlSurface + FocusRing，选中照 MenuItem checked
      treatment（accentMuted 持久底 + accentFg 半粗，中文不 700），悬停/按下走既有叠加层
      淡入 token，行高 32（controlHeight 档），文字左对齐，Tab 聚焦 + Space/Enter 选中；
      ui.md 组件归属表加行、视觉契约测试跟上
- [x] SettingsWindow.qml（src/app，property AppSession session，照 SettingsPage 分工）：
      840×600、最小 720×520、可拉伸；左栏 canvasSubtle 底 + 右缘 1px border.default 分界、
      固定 176 宽、纯文字无图标；右 pane 顶行分类大标题（20px 档）+ 右端「检查后端更新」，
      顶行下方 settingsNotice 细行（非空才出现、跨分类可见）；五类页常驻 visible 切换
      （不用 Loader：保未提交输入与滚动位置），各类独立 Flickable
- [x] 五类内容：常规（外观 / 媒体库 / 路由默认表 / 默认档位）、yt-dlp（状态卡 + 路径覆盖节）、
      抖音（状态卡）、微信视频号（状态卡 + 启动代理确认对话框）、dtk（状态卡）；
      四张 BackendStatusCard 本身不改，FolderDialog / startProxyDialog 随迁
- [x] Main.qml：SettingsPage 实例、settingsVisible、推入 Translate、主区视差与 enabled
      门禁全删；SettingsPage.qml 删除、CMake QML_FILES 随改；齿轮与 Ctrl+, 改
      `showSettingsWindow()`；代理芯片改 `showSettingsCategory("wechat")`；
      Ctrl+V / Ctrl+F 不再因设置被禁（主窗常驻可用）；解析窗无设置入口、不加
- [x] 窗口语义照解析窗：onClosing 接受关闭再藏（绝不 close.accepted = false，票 18 退出
      僵尸先例）；开时居中于主窗；关主窗仍退应用（closeAllWindows 收得到设置窗）
- [x] 明确不做：分类图标、组内箭头 roving focus、尺寸位置持久化、窗口级 Esc（Esc 归
      ComboBox 弹层与菜单）、模态、解析窗设置入口
- [x] 文档：ui.md 骨架 6 重写（独立设置窗 + 五类，反转理由记明）、骨架 7 深链措辞校准
      （滚到微信卡 → 切微信视频号类）、组件归属表 + NavItem、动效一节设置页推入/推出
      条款退役（窗口原生显隐，照解析窗无进场动画）；AGENTS.md 现状行回写；
      不立新 ADR（UI 结构契约变更，正典住 ui.md，照票 01 反转骨架 1 先例）
- [x] 测试：NavItem 视觉契约（选中底/字色、悬停叠加、焦点环、行高）先红后绿；
      样张 +2（浅深两主题设置窗形状）；四张卡契约与 tst_backendstatus 不动；全量 ctest 绿。
      **校准**：AppSession 不编进任何测试（全项目唯一链接 Qml 的类型，测试无 GUI），
      grilling 时「tst_applicationservice 测深链」前提不成立——照票 18 / 票 01 先例，
      AppSession 接线由真窗口验收兜，状态机是 bool + int + 信号的薄接线不另抽纯函数
- [x] 真窗口验收浅深两主题 + 注册表快照前后逐字一致；重点五件：芯片深链落微信类、
      Ctrl+, 主窗开/设置窗关、关即藏重开选中态还在、在飞下载进度切类不丢、
      yt-dlp/dtk 输入框未提交文字切类不丢

## Comments

### 2026-12-01 — grilling 定案（十问）

用户原始想法：「我想把本软件的设置页做成这样，独立窗口，还带有分类」（附 4K Video
Downloader+ 设置对话框截图：左栏常规/高级/连接/通知/授权，右 pane 分类内容）。

事实先行：设置页 SettingsPage.qml 是主窗整窗替换页（骨架 6「不做弹层」），不用 Loader
（在飞下载进度与环境探针不能被重建打断）；页内四张后端卡 + 媒体库 + yt-dlp 覆盖 + 外观 +
路由默认表 + 默认档位；两条深链（代理芯片 revealBackendCard(2) 滚到微信卡、Ctrl+, 来回切）；
设置页开着时主区 enabled: false、Ctrl+V/Ctrl+F 被禁；独立窗口先例是票 18 解析窗
（非模态、关即藏、居中、显隐状态机住 AppSession）；Button 四档 role 无持久选中态，
TabButton/MenuItem 是基础层内部件且语义不对——竖向单选导航是新形状。

十案逐问定案：① 设置页整体退役、设置窗是唯一住所（骨架 6 有意识反转，照票 01 反转骨架 1
先例记 ui.md）；② 分类方案 A 五类——常规（外观/媒体库/路由默认表/默认档位）+ 每后端一类，
yt-dlp 路径覆盖搬进 yt-dlp 类（分类粒度跟内容体量走，后端是唯一值得拆的部分）；
③ 窗口语义整套照解析窗——非模态、原生标题栏、任务栏独立一条、关即藏（接受关闭再藏）、
开时居中、显隐住 AppSession，主窗 enabled 门禁与快捷键禁用随之删除；④ 840×600、
最小 720×520、可拉伸，尺寸位置不持久化、每次显窗重新居中（注册表零新增）；⑤ 选中态留
窗体里（关即藏免费送）、首次默认常规、深链可覆盖、不持久化；⑥ 芯片深链开窗 + 切微信视频号
类 + 置前（滚动定位退役），主窗齿轮/Ctrl+, 幂等开 + 置前（非模态下「可见但被压底」该捞上来
不是藏掉，toggle 会干反事），设置窗内 Ctrl+, 藏窗，不做窗口级 Esc（归弹层与菜单）；
⑦ 「检查后端更新」住右 pane 顶行右端跨分类常驻（跨后端动作住页头的老理由原样成立），
settingsNotice 细行住顶行下方跨分类可见（跨分类事件不能瞎），窗口标题「设置」、右 pane
顶部是分类大标题；⑧ 基础层新增 NavItem（控件行为归基础层纪律，照票 19 首建 ToolTip 先例），
选中照 MenuItem checked treatment，左栏 app 层拼 canvasSubtle + 1px 分界、固定 176 宽、
纯文字（图标字体现有字形有限，五枚新字形是范围膨胀）、Tab + Space/Enter 不做 roving focus；
⑨ 五类页常驻 visible 切换不用 Loader（骨架 6 老约束延伸到分类维度：yt-dlp/dtk 输入框
「初值取一次自己管」模式，销毁重建丢未提交输入；滚动位置同理），各类独立 Flickable，
显隐 + 选中态住 AppSession（照解析窗分工）；⑩ 测试/文档/验收范围见票面 checklist，
不立新 ADR（UI 结构契约，正典住 ui.md）。

随案校准（实现期查实）：AppSession 不编进任何 GUI-less 测试（tests/CMakeLists.txt：
tst_applicationservice 只链 octograb_core），grilling ⑩ 里「tst_applicationservice 测
显隐/深链」前提不成立；照票 18（解析窗状态机同样薄接线、无直接单测）与票 01（AppSession
剪贴板接线由真窗口兜）先例，状态机由真窗口验收兜，NavItem 组件契约进 tst_visualfoundation。

### 2026-12-01 — 落地记

**实现形状**：AppSession 加 `settingsWindowVisible` / `settingsCategoryIndex` /
`settingsCategoryLabels` + `showSettingsWindow` / `showSettingsCategory(key)` /
`hideSettingsWindow` / `setSettingsCategoryIndex` + `settingsWindowRaiseRequested`
（照解析窗薄接线；key 表 general/ytdlp/douyin/wechat/dtk 与 labels 同序，深链认 key 不认
下标）。SettingsWindow.qml：左栏 176 宽 NavItem 五类；右 pane 顶行分类大标题 + 跨分类
「检查后端更新」+ settingsNotice 细行；五类页抽 inline component `CategoryPage`
（常驻 visible 切换 + 独立 Flickable，消五份同形状外壳）；四张卡由 **Instantiator**
重parent 进各类页列（yt-dlp 页内声明卡槽排在覆盖节前——Layouts 没有 order 附加属性，
布局顺序靠声明序）；旧页「后端」节供给来源说明拆四句随迁各类页。Main.qml 删
settingsVisible / 推入 Translate / 主区视差 / enabled 门禁，SettingsPage.qml 删除；
齿轮与代理芯片改 `showSettingsWindow` / `showSettingsCategory("wechat")`；Ctrl+V / Ctrl+F
解禁。NavItem：StrongFocus + Keys.onReturnPressed/onEnterPressed（票 19 同款坑）。
core 用户话术「到设置页…」改「到设置里…」（11 句）、注释改「设置窗」，两处
contains("设置页") 测试期望随改；ui 层过时注释（ProxyChip/ComboBox/SaveLocationPath/
Theme/BackendStatusCard）随清。

**真窗口抓到的四件真缺陷与修**：① `Layout.order` 不存在（Qt Quick Layouts 无此附加
属性）→ 卡槽声明序；② Repeater 对重parent 到不同父的 delegate 报 stackAfter 警告 →
Instantiator（专管「造出来放别处」）；③ **Ctrl+, 设置窗不响应**——根因是嵌套 Window 的
激活上报坏：`Window.active` 藏后仍报 true、两窗可同时 true，`Qt.application.focusWindow`
不跟实际焦点走（真窗口日志实测），两份同键快捷键还会被 Qt 判歧义丢掉 onActivated；
WindowShortcut 挂 Window 直下或 Item 下都不响应（票 18 解析窗 Ctrl+F「自动化投递不了」
同根因）。定型：**全应用单份应用作用域快捷键住 Main.qml，按 `activeFocusItem` 分岔**
（真焦点进出事件置/清，不经过坏上报）；④ NavItem Enter 路缺失（AbstractButton 只认空格，
票 19 实测先例）→ Keys 补；契约测试里 QTest `keyClick` 对 QQuickItem 递任何键都
qasciikey ASSERT（Qt 6.8 Windows 平台限制）→ 契约钉焦点环 / 真鼠标悬停门 / 鼠标选中，
键盘路由真窗口 SendInput 验（Tab 聚焦环可见、Space 选 yt-dlp、Return 选 dtk 实测过）。

**验收证据**（浅深两主题，真窗口）：五类页四卡落位正确（yt-dlp 卡 + 覆盖节、微信代理行、
dtk 配置段）；芯片深链 dtk→微信视频号 + 置前；Ctrl+, 主窗开 / 设置窗藏 / 主窗重开全过；
X 关即藏、重开选中态保留；输入框文字切类往返不丢、清除后注册表键复原；「检查后端更新」
在飞 notice 跨分类可见；深色两窗左栏 / 选中底 / notice 配色正确、复原跟随系统；
**注册表终态与验收前快照逐字一致（IDENTICAL）**，临时 .reg 与日志清掉。全量 ctest 16/16
（样张 expected 44→46）。

**code-review 两轴**：可执行发现均已修（NavItem Enter + 焦点环 / 悬停契约强化、供给说明
随迁、ui 层与 core 过时注释 / 话术、CategoryPage 抽取消五份重复）；判断项保留有据
（NavItem 最小宽借 `Theme.hitAreaToolbar` 照 TabButton 先例；分类顺序对齐收进
pageIndex + cpp key/labels 表 + backendPageColumns 三处、加一类动三处已是最简）。

**未做照票面**：分类图标、roving focus、尺寸位置持久化、窗口级 Esc、模态、解析窗设置入口。
**记一笔不在本票修**：嵌套 Window 激活上报坏同样影响解析窗 Ctrl+F（票 18 已记未机器验），
本票只修设置窗这条键路。**提交 d64272a 已推送**（2026-12-01 用户指令；推送前 L3 深度安全评审无发现）。