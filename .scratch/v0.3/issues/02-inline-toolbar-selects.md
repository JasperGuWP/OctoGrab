# 02 — 工具条改内联文字式下拉（对齐 4KVD+，反转 88px 盒子政策）

**What to build:** 类型/档位/格式/保存位置四颗下拉从「标准底盒子」改 4KVD+ 的
「灰标签 + 黑值 + ▾」内联文字式（无盒子、无边框底），悬停/聚焦态另定轻量形状；
弹层契约（可读下限 100、贴不下翻转、默认高亮、base opacity 进出）原样保留。
主窗与解析窗镜像。ui.md 骨架 1 的 88px 盒子宽度政策（2026-11-29 三轮定案）随本票反转，
反转理由与新的空间分配政策写回骨架 1。

**Blocked by:** 无

**Status:** done

- [x] 四颗下拉内联化：灰标签（fg.muted）+ 黑值（fg.default）+ E70D 箭头，无 ControlSurface 底；
      悬停/按压/焦点态形状立票时定（候选：值下划线 / 轻底纹，焦点环契约不破）
- [x] 宽度政策重定：内联式按内容自然宽 + 上限，保存位置仍吃余量；最坏摘要不省略或
      ElideRight 政策随新形状重测（88/100 两档契约测试随迁或退役，弹层可读下限保留）
- [x] 格式两级子菜单、保存位置就地菜单、灰掉 tooltip（interactive 机制）行为零回归
- [x] Smart Mode 开关（票 03）的摆位预留：按钮之后、类型之前（现勾选框位）
- [x] 测试：视觉契约随迁（先红后绿）、样张浅深两主题更新、全量 ctest 绿
- [x] 真窗口浅深两主题验收 + 注册表快照比对；ui.md 骨架 1/12/13 随改、AGENTS.md 回写

## Comments

### 2026-12-10 — 立票依据

用户四问定案 D2「改内联文字式」（plan.md）。参考：ref/off-1.3d9e432b.png
（Download Video ▾ / Quality Best ▾ / Format Auto ▾ / Save to Downloads ▾）。
注意：用户 2026-11-29 的紧凑偏好（保存位置空间优先）在内联式下自然满足，
新政策仍须保住「保存位置不被饿死」这条底线。
### 2026-12-10 — 落地记

**实现形状**：ComboBox 加 `inline` 变体（透明 ControlSurface：fill transparent /
edge borderTransparent / invisible 悬停按压底纹，焦点环照旧；padding space1；
背景隐式宽 0 → 按内容自然宽；值 fgDefault）；设置窗不写 inline、保留盒子。
TierSelect（工具条专用）直接 inline: true；FormatSelect / SaveLocationPath 直接内联化。
Main/ResolveWindow 撤六处 Layout.preferredWidth=toolbarSelectWidth；MetaLabel 升 14px
（与值同档，参考图形状）；Theme.toolbarSelectWidth token 退役，selectPopupMinWidth=100
与 toolbarSelectMinWidth=120 保留。保存位置箭头改紧跟路径文本（组 fillWidth 吃收缩但
箭头是值的一部分，参考图形状）。

**过程抓修两缺陷**：① FormatSelect contentItem 原 Row：摘要宽绑父宽、Row 隐式宽取子项
实际宽——撤背景 200 隐式宽后成环把摘要饿成 0（样张抓到「格式⌄」空盒）；改 Item 容器
（隐式宽取文本自然宽）断环，SaveLocationPath 同改。② 悬停 tooltip 与就地菜单同 y 开、
盖住菜单第一项（真窗口抓到）；两组件 onAboutToShow 收提示 + hovered 且菜单可见时不重启
提示计时；契约加断言「菜单开着时提示不许显」。

**测试**：视觉契约改内联形状断言（format/save 无盒底无边框、值黑字、焦点环不改字色）+
inline ComboBox 盒/内联往返 + 菜单开提示收；窄盒弹层下限案改显式 60 宽触发；
样张注释随校准（形状自动随组件）；全量 ctest 16/16。

**真窗口验收**：浅色 1282 内联形状（灰标签黑值灰箭头无盒）、格式菜单两项全显带箭头、
保存位置菜单两项首项默认高亮弹层铺满组宽、设置窗下拉保留盒子（inline 未漏）、
最大化 2000 宽深色两窗正确并复原跟随系统；注册表终态与验收前快照逐字一致（IDENTICAL）、
临时快照与日志清掉。**如实记**：900 宽缩窗时齿轮被推出窗——算得旧 88 盒政策最小总宽
约 1062px 同样溢出，属既有缺口非本票回归，ui.md 骨架 1 记一笔待独立票做窄窗降级；
深色在最大化宽度验（drag 终点不能超当前截图 bounds，改走最大化按钮）。

**未做照票面**：Smart Mode 摆位实现（票 03）、窄窗降级（独立票）。

### 2026-12-10 — 收口

提交 99339a0（2026-12-10 用户指令「提交票 02」，未推送）。票面置 done。
