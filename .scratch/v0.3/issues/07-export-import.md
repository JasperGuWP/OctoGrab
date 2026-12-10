# 07 — 导出/导入下载列表（JSON）

**What to build:** 对齐 4KVD+ 的导出/导入：全部库条目导出为单个 JSON（聚合 sidecar 事实），
导入按去重键吸收（已在库的不生第二行）。入口位置（设置窗常规类 vs 主窗菜单）立票时定。

**Blocked by:** 无

**Status:** ready-for-agent

- [ ] 导出：单 JSON 文件（FileDialog 保存），字段=sidecar 既有键集合，不含机器特定路径
      （localThumbnailPath 先例：绝对路径不进可移植产物；libraryPath 是否进 grilling 定）
- [ ] 导入：FileDialog 打开 → 校验形状 → 按去重键吸收；导入不触发下载（只建库记录 or
      建待下载行，grilling 定）；坏文件如实报 notice
- [ ] 测试先红后绿（往返/吸收/坏文件矩阵）+ 全量 ctest 绿 + 真窗口验收 + 注册表快照比对
- [ ] 文档随改

## Comments

### 2026-12-10 — 立票依据

plan.md F5，用户 D4 勾选（导出/代理/并发限速组）。