# 03 — Smart Mode 开关：开=粘贴一键直下（含合集整批），关=保留解析窗两步流

**What to build:** 工具条「解析后自动下载」勾选框升级为 4KVD+ 式 Smart Mode 开关
（灯泡图标 Switch 或 CheckBox 形态立票时定，基础层无 Switch 的先例约束随 grilling 复核）。
开 = 粘贴即按工具条预设直下：单条照旧，**合集解析完按去重后 N 条全部入队、解析窗不开**；
关 = 现状两步流（单条也开解析窗挑选）。QSettings 旧键迁移。ADR-0009「合集永远两步」修订。

**Blocked by:** 02

**Status:** done

- [x] 开关语义：开=单条+合集直下；关=全部走解析窗。默认开（继承旧勾选框默认）
- [x] 合集直下：解析结果到达 → 去重后 N 条全入队（markQueuedFor 既有接缝），解析窗不开；
      解析期间芯片「正在解析…」档保留；失败行走主列表既有失败态
- [x] 直投（douyin-downloader）与 dtk 分岔行为零回归（ADR-0010/0015）
- [x] 覆盖逃生门：关掉 Smart Mode 后出处覆盖入口回来（ADR-0009 代价账原样继承）
- [x] QSettings 旧键迁移（读旧写新、一次性），注册表终态验收
- [x] ADR-0009 修订段（合集两步 → 随 Smart Mode 分岔）；ui.md 骨架 9 重写；CONTEXT.md 词条随改
- [x] 测试：服务层/模型状态机矩阵（开/关 × 单条/合集/直投）先红后绿；全量 ctest 绿
- [x] 真窗口浅深两主题验收（含合集直下真跑）+ 注册表快照比对；AGENTS.md 回写

## Comments

### 2026-12-10 — 立票依据

用户四问定案 D1「混合式」（plan.md）：保住 ADR-0011 非模态解析窗，反转「合集永远两步」。
模态 Download Video 对话框仍不做。开关形态（Switch vs CheckBox）与合集直下的
「全选还是记住上次勾选」细节，实现前按 grilling 先例向用户确认一轮。

### 2026-12-10 — 落地记

**grilling 四问定案**（实现前一轮，用户逐题拍板 + 共识清单确认）：① 形态 = 灯泡 Switch +
文字「智能模式」（反转骨架 9「为一个开关新增一档基础控件不值」旧理由，基础层首建 Switch）；
② 合集直下 = 去重后全入队、不记勾选历史；③ 关时四组参数下拉常驻不隐藏（不学 4KVD+ 的消失
行为——我们没有模态参数窗，藏了下拉参数就没了预设入口）；④ dtk 主页批同样直下
（「零回归」指路由分岔不变：直投仍直投、dtk 仍真解析）。

**实现**：core `isSingleVideoResolve` 退役、换 `smartModeRequests`（领走全部未处理条目，
单条/合集/dtk 主页批/直投载体行一视同仁；已处理不领——统一到批量勾选「已处理行不可勾」口径，
重粘已在库链接不再悄悄重下，旧单视频判定不看 processed 的那半句随反转）；`resolveOpensWindow`
改「开关开且存在未处理行 → 不开；全已处理/零条 → 开」。AppSession `autoDownload` 全链改名
`smartMode`，QSettings 新键 `download/smartMode`、旧键 `download/autoAfterResolve` 启动一次性
迁移（读旧写新删旧键）。基础层 Switch.qml（轨道 40×20 全圆 + 拇指 16 走 transform 滑动、
ControlSurface 底、开态绿轨道白拇指）；Theme 新增 switchTrack/Thumb 尺寸与 switchOnBg 三态绿
（Primer button-primary 绿值、语义是「开」状态不是动作按钮，白拇指三态 ≥3:1 契约盯着）、
iconLightbulb E82F（两族栅格化比对确认灯泡字形后才进 Theme）；Main.qml 勾选框换灯泡 + Switch。
ui.md 骨架 9 重写 / 骨架 10、11 / 状态与反馈 3 / 批量节直下段 / 组件表 +Switch / 尺寸档 /
动效不缩清单 / 图标清单 / 偏离与新增随记；ADR-0009 修订段；CONTEXT.md +Smart Mode 词条、
解析窗词条校准；不立新 ADR（照票 01/02 反转骨架先例）。

**测试**：先红（新矩阵引用未存在的 smartModeRequests 编译红）后绿。tst_applicationservice
矩阵重写 +2（smartModeRequestsTakesEveryUnprocessedEntry / smartModeSkipsProcessedEntries /
smartModeOnQueuesTheWholeCollection 反转原「合集永不」断言 / resolveOpensWindowOnlyForPickableResults /
smartModeOnQueuesTheDtkHomepageBatch 真 DtkAdapter 指 loopback 假服务主页批整批入队入库），103 条；
视觉契约 test_switch_states（轨道/拇指/滑动补间不硬切/焦点环/禁用/不缩/白拇指对比度下限）+
E82F 码点钉死，37 条；样张 ticket01-paste-entry 改灯泡 Switch + 新增 v03ticket03-smart-mode
三态列（expected 48→50）；全量 ctest 16/16。

**真窗口验收**（夹具库隔离 .scratch/v0.3/acceptance-lib-03，验后整目录删）：迁移真验——
临时置旧键 false 启动 → 开关关、灯泡灰，注册表旧键已删新键 false；真鼠标点开 → 新键 true 持久化。
合集直下真跑：Angels 播放列表（票 01 同夹具链接）粘贴 → 芯片「正在解析…」、全程无解析窗 →
三条全入队住主列表（下载中/转换中）→ 经转换队列逐条入库（已处理徽章 + 播放叠层）。
关 + 单条（列表外视频）→ 解析窗开、一行可挑、出处覆盖入口在；关即藏 → 芯片「待挑选 1 条」。
深色三窗（主/解析/设置）正确并复原跟随系统；设置窗下拉保留盒子（inline 未漏）。
新分支真验：开着 Smart Mode 重粘已在库合集 → 开窗报「没有新条目／都已在库」、不重下。

**如实记**：① 设置窗原生关闭钮真鼠标两次未藏窗（疑点击被弹层 dismiss / 激活消费），
Ctrl+, 藏窗成功——该路径 v0.2 票 02 已验收、本票未碰设置窗，非本票回归，留观。
② 注册表清场：`reg delete /v` 曾留 download / library 两空壳键，整键删先被权限分类器拦、
后经用户明确拍板删除；终态 reg query 与基线逐字一致（键集与键值全同）。
③ before 快照在比对前被误删（diff 非 IDENTICAL 后顺手 rm 了），本轮 IDENTICAL 机械比对缺失，
改用 reg query 输出与基线逐字比对。剪贴板验后复原。
④ 拒收兜底语义：downloadBatch 丢无后端接的条目时窗口仍判不开（resolveOpensWindow 只看
有没有行可领），可挑行留藏起的窗里、靠「待挑选 N 条」芯片重开——单条时代同形、本票放大到整批，
芯片兜底是骨架 11 既有契约，不另加说明；记此一笔不定案改行为。

**code-review 两轴收口**（Standards 无硬违规；Spec 无 scope creep）：修四条——
① glossary 漂移：`maybeAutoDownload` → `maybeSmartModeDownload`、测试助手 `autoDownloadRequests`
→ `smartRequests`、抖音路由测试名随改（CONTEXT.md 词条已列「自动下载」为回避旧名）；
② 判据双写：`resolveOpensWindow` 改调 `smartModeRequests(entries).isEmpty()`，与入队判定共享同一谓词；
③ ui.md 骨架 10 残留「开解析窗」无条件句改「开不开窗随 Smart Mode（骨架 9）」；
④ 圆角四档行补 Switch 轨道用 radius.full。留观不改：样张灯泡+Switch 块内联复制（既有样张风格）、
Switch/CheckBox 骨架同形（本仓 Basic 覆写既定模式）、灯泡装饰不在命中区（形状定案只定形状）、
迁移旧键无条件覆盖新键（降级再升级边缘，一次性迁移假设下不预建门）。修后全量 ctest 16/16 复绿。

**未做照票面**：无。窄窗工具条溢出降级仍待独立票（票 02 记的既有缺口，本票开关比原勾选框
略宽约 20px，缺口性质不变）。

**提交**：b4936e2（2026-12-10 用户指令「提交」，未推送）。