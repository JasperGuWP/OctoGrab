# 01 — 列表信息对齐：帧率数值列 + 缩略图播放叠层 + 计数与排序

**What to build:** 对齐 4KVD+ 列表行的信息密度与列表头部的组织能力，三件：
① 帧率进数值列（yt-dlp 解析补 fps、sidecar 持久化、模型角色、EntryRow 第三数值列）；
② 库条目缩略图中央加播放叠层（点击=既有播放动作）；③ tab 行右端加「N 条」计数与
排序菜单（默认/名称/上传日期）。大小/分辨率下载前已显示（yt-dlp 解析即填），不重做。

**Blocked by:** 无

**Status:** done

- [x] MediaEntry 加 `std::optional<int> fps`（yt-dlp `fps` 字段四舍五入；29.97→30）；
      sidecar 键 `fps` 写入/重建读回（照 sizeBytes 先例，缺省不写）；
      dtk/抖音/微信适配器不报 fps 就不填（缺字段整段省略，不猜）
- [x] EntryListModel 加 FpsTextRole（"30fps"，无值空串）；EntryRow 加 fpsText 属性与
      第三 MetricColumn（固定列宽新 token，空值仍占位——数值列行间对齐政策不变）；
      主窗与解析窗 delegate 随接（同一 EntryRow，自动镜像）
- [x] 播放叠层：库条目缩略图中央 scrim 圆底 + E768 播放字形，点击触发既有 playClicked；
      非库行不画（没有可播的本地文件）；常驻显形不依赖 hover（键盘可达契约：行尾播放钮
      已在，叠层是鼠标捷径不是唯一入口）；叠层不压进度 overlay 与时长角标的层序
- [x] 计数：tab 行右端「N 条」，N=过滤后可见行数（绑 ListView.count），随分类/搜索联动
- [x] 排序：计数旁排序菜单（默认/名称/上传日期，当前项打勾，照 MenuItem 契约）；
      模型 setSortOrder，**排序只作用于库段**——非库行在前、库行在后的分区不变（票 18），
      在飞段恒首次出现序（重排它进度行会乱跳）；库段内默认=首次出现序；名称用
      localeAwareCompare；上传日期缺值排段尾；
      排序不持久化（会话内有效，注册表零新增）；解析窗不加排序（批次序=后端序，纯挑选面）
- [x] 测试先红后绿：tst_ytdlpadapter fps 矩阵（有/无/浮点取整）；tst_entrylist fpsText 角色 +
      排序矩阵（默认稳定/名称/日期缺值段尾/分区不变/过滤叠加）；sidecar fps 往返；
      视觉契约机器可查半（新列宽 token、叠层显隐绑定）；样张浅深两主题新列（expected 数随增）
- [x] 全量 ctest 绿；真窗口浅深两主题验收：yt-dlp 解析行帧率列显值、无 fps 后端行列留空不跳位、
      库行缩略图叠层点击真播放、计数随搜索/分类联动、三种排序真窗口核对、
      注册表终态与验收前快照逐字一致
- [x] 文档：ui.md「条目行的密度」补帧率列与播放叠层、tab 行补计数/排序条款；AGENTS.md 现状行回写

## Comments

### 2026-12-10 — 立票事实校准

plan.md 原写「元数据行补大小/分辨率/帧率」，实测校准：大小/分辨率下载前已显示
（ytdlpoutput.cpp 解析即填 filesize/filesize_approx/height，EntryRow 已有两个 MetricColumn），
本票只补帧率。tab 已是六个（含播放列表/频道，票 05 加回），计数/排序住 tab 行右端、
搜索框左侧。排序与票 18「在飞在前」分区的关系定案：段内排序、分区不变——重排在飞段
会让进度行乱跳（行号会跳的列表点不准，模型注释既有理由）。

### 2026-12-10 — 落地记

**实现形状**：core 三件——MediaEntry.fps（optional<int>）、ytdlpoutput 解析 `fps`
（qRound 取整、>0 才收，0/缺失按没报）、medialibrary sidecar 键 `fps` 写/读照
sizeBytes 先例。模型：FpsTextRole（"30fps"/空串）+ SortOrder 三档表（kSortChoices，
照 kCategoryChoices 双向表先例）+ setSortOrder + visibleSourceRows 段内 stable_sort
（分区键 = libraryPath 空否；名称 localeAwareCompare；日期新在前、缺值段尾；Default
比较器恒假保原序）。AppSession.sortOrderIndex / setSortOrderIndex 照 categoryIndex
先例（只递主列表模型，批次模型不随排序）。QML：Theme.fpsColumnWidth=44、
Theme.iconSort=E8CB（上下箭头，字形经栅格化比对清单）、EntryRow 第三 MetricColumn +
库行缩略图播放叠层（scrim 圆底 28×28 + E768，MouseArea 递 playClicked，常驻显形）、
Main.qml tab 行「N 条」+ 排序 IconButton 就地 Menu（MenuItem checkable 打勾）、
Main/ResolveWindow delegate 接 fpsText。

**测试**：tst_ytdlpadapter +1（浮点取整/0/缺失矩阵）+ fixture 断言 fps=25；
tst_entrylist +6（fpsText、默认序、名称段内、日期新在前缺值段尾、表双向、sort 跨
sync/过滤存活）；tst_applicationservice sidecar 三处随 fps；视觉契约列位断言改三列 +
叠层显隐/点击新测试（finder 按固定尺寸认——空时长角标宽 8 时 radius×2 也等于宽，
光看圆形会认错，先红后绿抓出）；样张 v03ticket01-list-info 浅深两张（expected 46→48）。
全量 ctest 16/16。

**真窗口验收**（夹具库隔离 .scratch/v0.3/acceptance-lib，验后整目录删除）：
Rick Astley 播放列表真解析开解析窗三行全显 25fps；720p 下两条入转换队列（MP4 目标）
入库后库行帧率列对齐、缺值行占位不漂；库行缩略图叠层点击真起 PotPlayer 播该 mp4；
计数 0→2→3 条、搜索 keep 联动 1 条；排序菜单三档默认带勾、切上传日期可见重排
（夹具 Angels sidecar 日期改 2020 后沉底——原三行扫描序/名称序/日期序恰好全同，
不改夹具看不出重排，如实记）；芯片重开解析窗、关即藏照旧；深色两窗正确并复原跟随系统。
注册表终态与验收前快照逐字一致（IDENTICAL；库目录原无键、临时键验后整键删除），
剪贴板验后复原（验收期放过播放列表链接与搜索词 keep）。

**验收期环境插曲**（不入提交）：中文 IME 候选窗截键导致 type_text 乱码，搜索词改走
UIA set_value；CMakeUserPresets.json Qt-Default inherits:null 同款环境问题再修一次。

**未做照票面**：解析窗排序（批次序 = 后端序）、排序持久化（会话内有效）。

### 2026-12-10 — code-review 两轴与修复

Standards 轴无硬违反；判断项三条全修：① 分段判据双写（segmentOf 认 libraryPath、
Processed 分类认 downloadState）统一认 downloadState；② sidecar 读回 fps:0 直收会显
「0fps」，读侧加 >0 门（+新测试 zeroFpsInSidecarReadsAsUnreported，patchSidecar 先例）；
③ `<qmath.h>` 改 CamelCase `<QtMath>`。Spec 轴三条疑点全修：① fps 门在取整前漏了
0<fps<0.5 取整成 0 的边界，门移到取整后（矩阵 +0.4 案）；② 叠层原住 EntryRow、z 序压
时长角标（28px 圆与角标几何重叠），搬进 Thumbnail 声明在角标之前（层序 图<叠层<角标，
跨父项 z 序做不到），ui.md 组件表/密度节随记；③ 在飞段参与排序与「重排进度行乱跳」的
立票理由张力——定案排序只作用库段、在飞段恒原序（测试期望随改，ui.md 骨架 15 随校准）。
修复后全量 ctest 16/16，样张浅深复看出角标完整压叠层。

### 2026-12-10 — 收口

提交 47c70e6（2026-12-10 用户指令「提交」，未推送）。票面置 done。