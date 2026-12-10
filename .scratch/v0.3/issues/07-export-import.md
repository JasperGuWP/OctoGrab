# 07 — 导出/导入下载列表（JSON）

**What to build:** 对齐 4KVD+ 的导出/导入：全部库条目导出为单个 JSON（聚合 sidecar 事实），
导入按去重键吸收（已在库的不生第二行）。入口=设置窗常规类媒体库节（定案 6）。

**Blocked by:** 无

**Status:** done

- [x] 导出：单 JSON 文件（FileDialog 保存），字段=sidecar 既有键集合原样（含 fileName、
      subtitleLanguages），缺值整段省略；绝对路径不进（libraryPath/localThumbnailPath
      既有政策，定案 3）
- [x] 导入：FileDialog 打开 → 校验形状 → 按去重键吸收；导入产出会话态待下载行、
      不触发下载（定案 1）；坏条跳过好条照收、整文件坏才整败，notice 报三段计数（定案 5）
- [x] 测试先红后绿（往返/吸收/坏文件矩阵）+ 全量 ctest 绿 + 真窗口验收 + 注册表快照比对
- [x] 文档随改

## Comments

### 2026-12-10 — 立票依据

plan.md F5，用户 D4 勾选（导出/代理/并发限速组）。

### 2026-12-10 — grilling 七问定案（用户逐题确认）

事实底座（代码查证，非决策）：sidecar 本来就可移植（libraryPath 由目录+fileName 派生、
localThumbnailPath 靠命名约定发现，绝对路径从不进 sidecar）；库条目必须有媒体文件存在
（entryFromSidecar 见文件不在就不索引，MediaLibrary 无「无文件登记」API）——「导入只建
库记录」与票 03「库目录是唯一事实来源」定案正面冲突；主窗无菜单栏（ui.md 不做），
设置窗常规类已有媒体库节；4KVD+ 导出入口位置研究文档未记。

1. **导入语义 = 会话态待下载行（A）**：导入产出主列表 pending 行，不自动下载，重启即散
   （与解析结果同待遇）；不建库记录（票 03 定案不动）；持久待下载清单（选项 B）如将来
   要做另立票；建库记录（选项 C）排除——会造出「看得见、播不了」的幽灵行。
2. **导出范围 = 全部库条目**：无视 tab/搜索过滤、不受排序影响，按库序（最近入库在前）写；
   非库行（在飞/待下载/失败）不导——会话时效字段进不了可移植产物。过滤视图导出不做。
3. **字段 = sidecar 键集合原样照搬**：platform、contentId、title、sourceUrl、thumbnailUrl、
   mediaType、fileName、author、durationSeconds、sizeBytes、resolutionHeight、fps、
   uploadDate、provenance{backend, watermarkFree}、collection{kind, title}、
   subtitleLanguages；缺值整段省略照旧——导出条目与盘上 sidecar 字节形状一致，
   导出=聚合 sidecar，零新序列化逻辑。fileName/subtitleLanguages 对重新下载无消费方
   但是相对名/清单非机器路径，留着保对称性。导入校验复用 entryFromSidecar 同一套
   硬门槛（platform/contentId/fileName/mediaType/backend 缺一即弃），只免查文件存在。
4. **吸收细则**：文件内同键收第一条后面静默跳过（与解析去重同口径）；键已在库不生
   第二行；撞既有非库行（解析/在飞/失败）不生第二行、不覆盖其状态（行身份本来就是
   去重键，模型层天然吸收）；微信哈希键条目照导照收不特判——sourceUrl 空就空着
   （后端没报不猜），点下载走不通如实报失败，不发明「导入预检可下载性」；导出侧
   也不剔除（定案 2 不打折）。
5. **坏文件 = 跳过继续（乙）+ 三段计数 notice**：整文件坏（读不出/不是 JSON/顶层形状
   不对）整败如实报；个别条目坏跳过、好条照收（与库重建「弃那条不弃库」哲学同构）；
   notice 报「导入 N 条新条目，吸收 K 条已在库，跳过 M 条坏条目」；成功路也报计数；
   空文件/全吸收报 0 条不算失败。
6. **入口 = 设置窗常规类媒体库节（A）**：紧挨「库目录+换目录…」加「导出列表… /
   导入列表…」两按钮；notice 走 settingsNotice 细行既有接缝（票 19 按入口路由先例）；
   主窗交互面零改动（不反转 ui.md 不做菜单栏定案，窄窗溢出独立票不受影响）。
7. **文件形状与对话框细则**：顶层信封 `{"version": 1, "entries": [...]}`，导入校验
   version 必须是 1、认不出整败（不猜）；导出默认文件名 `octograb-export-<yyyyMMdd>.json`
   预填可改；导出/导入对话框起始目录都=库目录，不记忆上次目录（零注册表新增）；
   过滤器 `JSON 文件 (*.json)`；覆盖确认交原生保存对话框自带语义；空库照导
   （entries: []）按钮不灰，导入空 entries 报 0 条不算失败。

实现落点（由定案推导）：服务层加导出/导入入口（导出聚合 sidecar 形状、导入注入解析
结果接缝走既有 sync 吸收），首个 FileDialog 住 SettingsWindow.qml（QtQuick.Dialogs
依赖已声明，现有先例仅 FolderDialog）；测试先红后绿（往返/吸收/坏文件矩阵）+ 全量
ctest + 真窗口浅深两主题验收 + 注册表快照比对（预期零新增键）；文档随改（ui.md
骨架 16、CONTEXT.md 词条）。

### 2026-12-10 — 落地记

形状：导出 = 聚合 sidecar，零新序列化——medialibrary 把写侧拆出 `sidecarObjectFor`
（writeSidecar 与新增 `MediaLibrary::exportedEntries()` 共用）、读侧拆出
`entryFromSidecarObject`（硬门槛 platform/contentId/fileName/mediaType/backend 缺一即弃，
只认对象形状、不查文件存在、不填 libraryPath/localThumbnailPath；库重建的按文件外壳
`entryFromSidecar` 在其上叠文件存在检查 + 库路径 + 首帧发现）。服务层 `exportLibrary`
写信封 `{"version":1,"entries":[…]}`（QSaveFile、库序、无视过滤排序、非库行不导）；
`importLibrary` 校验信封（version 必须 1、认不出整败）→ 逐条 entryFromSidecarObject
（坏条 skipped++）→ 文件内同键收第一条静默跳过 → 键已在库 absorbed++ → 其余产
RoutedEntry（routes 按路由表算好、**provenance 清掉**——待下载行与解析结果同待遇，
出处显 routes 可覆盖不是历史既成事实）。导入不改服务层任何既有状态；注入主列表待下载
桶（m_taken）由 AppSession `importList` 做：撞既有非库行（m_taken ∪ resolvedEntries，
含在飞/失败/直投载体）静默吸收不生第二行不覆盖状态，真注入数即 notice 的 N。
`exportList`/`importList` 结果走 settingsNotice（导出「导出了 N 条库条目。」/导入三段
计数「导入 N 条新条目，吸收 K 条已在库，跳过 M 条坏条目。」，整文件坏走 severe）。
设置窗常规类媒体库节「库目录+换目录…」下方加「导出列表… / 导入列表…」两颗标准按钮
（空库不灰）；两个 FileDialog（SaveFile/OpenFile）起始目录每次重设 = 库目录、导出默认名
`octograb-export-<yyyyMMdd>.json` 预填可改、过滤器 `JSON 文件 (*.json)`、defaultSuffix json、
覆盖确认交原生。file:/// URL ↔ 本地路径抽 `urlToLocalPath`（**decodeURIComponent**，
修含空格路径变字面 %20 的缺陷）/`localPathToFolderUrl` 两helper 共用。去重键拼法下沉
core `dedupeKey(MediaEntry)`（mediaentry.h），entrylistmodel/appsession/服务层导入共用一处。

测试：tst_applicationservice +11（导出信封与 sidecar 字节形状一致/空库/不可写路径失败、
导入往返成待下载行（provenance 清/routes 算好/不建库记录不触发下载）、已在库吸收、
坏条跳过好条照收（缺 contentId/fileName/坏 mediaType/坏 backend/非对象）、整文件坏矩阵
（读不出/不是 JSON/顶层数组/缺 version/version≠1/entries 非数组）、空 entries 报 0、
文件内同键收第一条、微信哈希键 routes 空、不建库记录不触发下载），全量 ctest 16/16
（tst_visualfoundation 首轮偶发焦点竞态失败、单跑与复跑全绿）。真窗口浅深两主题验收
（隔离库 build/accept-07-lib 验后整删）：浅色设置窗媒体库节两按钮渲染、导出对话框起始
目录=库目录+默认名预填+JSON 过滤器、导出落盘信封与 sidecar 形状一致（绝对路径不进、
缺 fps 整段省略）、notice「导出了 2 条库条目。」、导入同文件「吸收 2 条已在库」、
导入新+坏+重复文件「导入 1 新/吸收 0/跳过 1」且主列表顶部出现待下载行（下载钮、
routes 出处 yt-dlp、无已处理徽章、在库行前）、深色两窗渲染正确、重启待下载行散（会话态）
深色持久库重建；含空格文件名导出/导入双向真验（decodeURIComponent 修复闭环，落盘为
真空格名非 %20）。注册表终态与基线逐字 IDENTICAL（零新增键，隔离库目录键验后删净）。

code-review 两轴：Standards 无硬违规，修三条判断性（去重键拼法下沉 core dedupeKey
照票 05 下沉先例、QML file URL 转换抽两 helper、坏文件矩阵测试抽 writeRawFile），
留观一条（exportLibrary/importLibrary 命名 vs 词条「下载清单」——服务层操作库索引、
会话层 exportList/importList 是用户动作，分层命名可辩护，不改）；Spec 修一条阻断
（selectedFile.toString() 不解码 %20，含空格路径写错地方——改 decodeURIComponent，
真窗口含空格文件名双向复验），无 scope creep（defaultSuffix/导出成功 notice/清 provenance
均定案推导）。文档：ui.md 新增骨架 17（设置窗媒体库节导出/导入，骨架 16 是字幕节故另立）、
CONTEXT.md +下载清单词条、不立新 ADR（照票 01–06 先例）。

落地提交 c5c5693（2026-12-10 /implement 指令「提交」，未推送），票面 Status 与本句随收口。