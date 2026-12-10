# 04 — 解析窗质量选择升级：每档带编码·帧率·预估大小

**What to build:** 对齐 4KVD+ Download Video 对话框的质量单选列表（ref/off-4.fe93fa5e.png）：
解析窗的档位选择从「档位名」升级为「档位 + 编码 + 帧率 + 预估大小」的列表形态。
服务层扩 yt-dlp format 级元数据管线（解析时取各档 bestvideo 的 vcodec/acodec/fps/filesize）。
模态对话框不做（D1），列表住解析窗。

**Blocked by:** 01

**Status:** done

- [x] 服务层：yt-dlp 解析返回 format 级元数据（每档候选的编码/帧率/预估大小），
      纯函数可测；解析耗时预算实测（--dump-single-json 已含 formats，优先复用不二次起进程）
- [x] 解析窗档位选择新形状（列表 vs 增强下拉，立票 grilling 定）；灰档原因机制保留；
      dtk/抖音全灰政策不变（票 06/23）
- [x] 主工具条档位盒摘要是否随改（只报档位名 vs 带大小），grilling 定
- [x] 测试先红后绿 + 全量 ctest 绿 + 真窗口浅深两主题验收 + 注册表快照比对
- [x] ui.md / ADR 随改、AGENTS.md 回写

## Comments

### 2026-12-10 — 立票依据

plan.md 票 04。needs-info：format 元数据管线的耗时与形状需先探针实测 + 一轮 grilling
（列表住解析窗哪一段、与现有 TierSelect 的关系、音频档怎么显）。

### 2026-12-10 — 探针实测（真 yt-dlp + 真 YouTube 4K60 视频 LXb3EKWsInQ）

证据住 `probe-04/dump.json`（191KB 完整 --dump-json 输出）。

1. **无需二次起进程**：现有解析命令 `--dump-json`（ytdlpoutput.cpp resolveArguments）
   输出本就含 `formats` 数组。实测 4.96s / 191KB / 69 个 format（53 真视频 + 10 纯音频
   + 6 storyboard 假格式，storyboard 靠 protocol=mhtml / vcodec=images 排除）。
   解析耗时预算 = 既有解析耗时，零新增进程。
2. **字段覆盖率**：vcodec/acodec/fps/height/tbr 53/53 全有；filesize/filesize_approx
   只有 30/53，但缺大小的 23 个全有 tbr → tbr×duration 估算兜底后大小 100% 可得
   （「预估大小」措辞成立）。分辨率阶梯 2160/1440/1080/720/480/360/240/144，
   同分辨率多编码变体（av01/vp9/avc1）多帧率（480p 以下 30/60 两档）。
3. **选择器分歧（核心风险）**：yt-dlp 真跑 `-f bestvideo[height<=X]+bestaudio` 三档
   实选 av01+opus（701/699/698+251，971/205/129MB）；朴素 (height,fps,tbr) 排序
   自选会选到 vp9——yt-dlp 默认 format sort 不透明，纯函数复刻有「显示的编码/大小
   与实际下载不一致」风险。备选：下载时钉死 format_id（显示与下载按构造一致，
   但要改 downloadArguments 的 -f 表达式 + 失效兜底）。
4. **逐档问 yt-dlp 不可行**：`--simulate -f <cap> --print` 每档 ~3.7s/条，
   100 条合集 ×3 档 = 300 次进程，预算爆掉。
5. **形状张力**：4KVD+ 质量列表是单视频逐 format 单选；OctoGrab 档位是全局五档预设
   （原始/最高可用/4K/1080p/720p）作用于整批 N 条。列表给哪条视频的 formats、
   与 TierSelect 什么关系、音频档怎么显——grilling 定。

### 2026-12-10 — grilling 八问定案（用户逐问拍板，置 ready-for-agent）

1. **全局五档预设不动**：质量列表只是档位的增强展示；批量语义、Smart Mode 预设全不变。
2. **仅解析窗待挑条目恰好 1 条时增强**（selectableRowCount()==1）；≥2 条纯档位名。
3. **钉死 format_id**：单条批的下载（解析窗点下载 + Smart Mode 单条直下 + 该条失败重试）
   -f 钉死显示的那个格式，带 height-cap 兜底链（失效静默回退）；批 ≥2 不动。
   钉死开关住 AppSession 派发点（entry 副本记忆only 标记），适配器签名零改动。
4. **增强下拉**：复用 ComboBox detailTexts（灰档原因与元数据同槽互斥），不新增组件、
   不做窗内单选列表。
5. **音频不增强**：类型=音频时档位下拉现状不动；音频格式归票 06。
6. **主窗工具条不改**：增强只住解析窗档位下拉。
7. **单行全量附注**：`2160p · AV01 · 60fps · 约971MB`——永远带实际分辨率（回退诚实）；
   编码友好名 av01→AV01 / vp9,vp09→VP9 / avc1→H.264 / hev1,hvc1→H.265；
   估算大小带「约」、实报不带；缺字段整段省略。增强模式弹层宽随最宽项撑开（窗宽封顶），
   非增强弹层契约不动（ComboBox 加 fitPopupToContent，解析窗 TierSelect 开）。
8. **候选管线**：解析时纯函数从既有 --dump-json formats 算五档候选（零新增进程），
   住 MediaEntry 记忆only（不进 sidecar，照 localThumbnailPath 先例）；
   formats 缺失（dtk/抖音/微信路）→ 无候选 → 不增强不钉死，灰档机制零回归。
   候选排序：height≤cap → fps → 编码偏好 av01>VP9>H.264 → tbr；大小实报优先、
   tbr×duration 估算兜底（探针 23/23 缺实报者全有 tbr）。

文档：不立新 ADR（照票 01/02/03 先例）；ui.md 弹层契约 + 组件表、CONTEXT.md 词条、
AGENTS.md 回写。验收照仓库节奏：先红后绿 + 全量 ctest + 真窗口浅深 + 注册表快照比对。

### 2026-12-10 — code-review 两轴修回

Standards 无硬违规；判断性提示修三条：appsession 新增两处去重键比较提取
`sameDedupeKey`；`capFor` 上移反哺 `formatSelector`（档→上限知识一份）；
`soleSelectableEntry` 注释半句失准校准。族识别跨层共享与 formatBytes 住
entrylistmodel 两条留观（显示分层有文档背书 / app 内部复用先例）。
Spec 抓两真边界错 + 一边缘，全修：
① 重试判据改「认派发时记下的承诺」——takeEntries 把 pinTierFormats 随领走行记住，
   pinFormatsFor 重试路读标记不事后反推（原反推在「批量一条入库 prune 后误钉」与
   「单条失败后有新批待挑漏钉」两边界错）；
② 无纯音频流站点不报 video-only 候选（钉死会下成无声视频且 id 有效不触发兜底），
   只认合流或整段缺席，补测试案；
③ 撑开弹层改绑 `qualityTierDetailsEnhanced`（增强态才开），批量/音频/灰档弹层契约
   一字不动（原恒开与决策 7 有出入）。
补账：tst_entrylist +1（附注拼装与友好名纯函数矩阵）、tst_ytdlpadapter 无声视频案、
重试路真窗口验证（D 阶段：批量失败重试不钉 / 单条失败+新批待挑重试钉）。

### 2026-12-10 — 落地记

形状照八问定案：core `tierFormatsFromInfo` 纯函数（formats → 五档候选，排序
height≤cap→fps→av01>VP9>H.264→https>m3u8→tbr；音频非 drc→abr；大小实报优先
tbr×duration 估算；无纯音频流不报 video-only 候选）+ `pinnedFormatFor` +
`downloadArguments` 钉死参数（id+id/既有表达式兜底链）；MediaEntry 记忆only
`tierFormats`/`pinTierFormats`（sidecar 零改动）；AppSession `qualityTierDetails` /
`qualityTierDetailsEnhanced` / `soleSelectableEntry` / `pinFormatsFor`（重试认
takeEntries 记下的派发承诺），四派发点置标记；TierSelect `details` 槽、ComboBox
`fitPopupToContent` + `delegateInsets` 回写撑宽（增强态才开）；ResolveWindow 绑定。
测试：tst_ytdlpadapter +8、tst_entrylist +1、视觉契约 +1、样张 +2/主题
（expected 50→54），先红后绿，全量 ctest 16/16。
真窗口验收（浅深两主题）：单条附注真值 926 MB（1024 进位）与撑宽弹层标签全显；
1080p 钉死下载命令行 `-f 699+251/bestvideo[height<=1080]+bestaudio/best[height<=1080]`
→ 经 MP4·H.264 转换缝入库 ffprobe h264 1920×1080；Smart Mode 单条直下钉死
`399+140/bestvideo*+bestaudio/best` 不开窗；合集 3 条纯档位名窄弹层；音频不增强；
240p 与 1080p24 老视频上档如实显实际分辨率；深色主窗直下态 + 解析窗附注弹层正确。
重试两边界（watcher 精确杀下载进程制造失败态）：批量失败重试 = 纯档位表达式不钉；
单条失败后新批待挑重试 = 钉死 `399+251/…`（派发承诺随领走行记住）。
清场：隔离库两目录验后整删、剪贴板复原、系统主题复原、注册表值级复原 + 空壳键经
用户拍板删净，终态与基线逐字一致（IDENTICAL）。
如实记：运行中窗口不响应注册表+广播的主题切换（Qt 启动读），深色经重启验；
增量构建曾致 MediaEntry 布局 ODR 段错误，干净重建复绿（非代码缺陷）；
D 阶段前两轮杀进程时机错过致下载完成，改 watcher 后精确成立。
文档：ui.md 骨架 1 / ComboBox 弹层节 / 组件表 TierSelect、CONTEXT.md +格式候选与钉死、
AGENTS.md 现状行、不立新 ADR。提交：9f6df2b（2026-12-10 用户指令「提交」，未推送）。