# 14 — SelectionBar 加「反选」

**What to build:** 批量操作条上、「全选」右侧加一颗 ghost 角色的文字按钮「反选」，作用域与全选
同一个：**当前可见的可勾行**（`EntryListModel::invertVisibleSelection()`）。切到「视频」tab 再反选
只翻视频那部分，音频的勾选原样留着。不进工具条——工具条那三个（类型 / 档位 / 保存位置）是全局参数，
反选只管这一批，归属与全选一致。

**Blocked by:** 无（票 05 的 `SelectionBar` 与勾选机制已 done）

**Status:** ready-for-agent

- [ ] `EntryListModel` 加 `invertVisibleSelection()`：只作用于 `m_visible` 里 `isSelectable` 为真的行，
      取反后发 `selectionChanged()` 与对应行的 `dataChanged`（照 `setAllVisibleSelected` 的形状）
- [ ] 库行、排队中、下载中的行不受反选影响（它们本就不可勾，反选不许悄悄给它们勾上）
- [ ] 反选两次回到原状（幂等），且跨过滤保留的勾选不被反选清掉：在「视频」tab 反选后切回「全部」，
      音频那部分的勾选与反选前一致
- [ ] `AppSession` 加 `Q_INVOKABLE void invertSelection()` 转发（与既有 `setAllSelected` 同一层分工）
- [ ] `SelectionBar` 加 `signal invertClicked()`，按钮摆在全选勾选框右侧、「本次 N 条 · 已选 M 条」左侧；
      整条已经由 `hasVisibleSelectableRows()` 门控，所以按钮不需要自己的禁用条件
- [ ] `Main.qml` 接线
- [ ] tst_entrylist 覆盖上面四条模型行为；全量 ctest 绿
- [ ] 真窗口验收（浅深两主题）：勾几条 → 反选 → 「已选 M 条」与全选三态都对；切 tab 反选只翻局部
- [ ] ui.md 已按本票回写（「批量」节的**反选**段 + 组件归属表 `SelectionBar` 行）；实现若与本条冲突，
      以实现为准并回改 ui.md

## Comments

### 2026-11-09 — grilling 定案（作用域为什么是可见行）

用户原始想法是「解析出的视频列表用新窗口弹窗显示，勾选确认后开始下载，还要加上全选和反选」。
grilling 的结论是**弹窗整个否掉**（ADR-0009、ui.md 屏幕骨架 4）：主列表已经就是那个勾选确认界面，
新解析的行默认全勾、全选三态、勾选跨过滤保留、「下载所选」批量下，弹窗只是同一批条目的第二个入口，
而「不点取消就不关」会把可以慢慢挑、关掉明天再下的持久列表变成必须当场决定的阻塞对话。弹窗里
唯一缺的功能就是「反选」，于是它落到 `SelectionBar` 上，成本从「建一个新窗口」降到「加一颗按钮」。

作用域选**可见行**（C1）而不是全部可勾行（C2），理由不是与全选对称这种美学，是**可问责**：
C2 会改到用户此刻看不见的行，结果是「已选 M 条」跳出一个他对不上号的数字，要验证就得逐个 tab 翻一遍。
C1 的每一下都发生在他眼前。代价是 C1 在过滤态下只是局部翻面、用户可能误以为是整批——但这和全选在
过滤态下只全选可见行是**同一个误解**，已被现有设计接受（`SelectionBar` 的注释就写着「用户看到的是
哪一批，那一颗勾选框管的就是哪一批」），不为反选单独破例。

顺带查到一条与本票无关但值得记的事实：上一次解析出来但**没下载也没在飞**的待下载行与失败行，会在
新解析时从列表消失——`sync()` 只显式留住 queued / downloading 两种状态（`entrylistmodel.cpp:293`，
理由是进度事件还在来）。票 05 的 code review 已经处理过它的入库那一面
（`batchInProgressStillIngestsAfterANewResolve`），所以这是有意的行为，不是缺陷；它同时也是
「可勾的行恰好等于这一批」这条不变量的来源，票 15 的「本次 N 条」靠它成立。
