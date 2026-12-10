# 04 — 解析窗质量选择升级：每档带编码·帧率·预估大小

**What to build:** 对齐 4KVD+ Download Video 对话框的质量单选列表（ref/off-4.fe93fa5e.png）：
解析窗的档位选择从「档位名」升级为「档位 + 编码 + 帧率 + 预估大小」的列表形态。
服务层扩 yt-dlp format 级元数据管线（解析时取各档 bestvideo 的 vcodec/acodec/fps/filesize）。
模态对话框不做（D1），列表住解析窗。

**Blocked by:** 01

**Status:** needs-info

- [ ] 服务层：yt-dlp 解析返回 format 级元数据（每档候选的编码/帧率/预估大小），
      纯函数可测；解析耗时预算实测（--dump-single-json 已含 formats，优先复用不二次起进程）
- [ ] 解析窗档位选择新形状（列表 vs 增强下拉，立票 grilling 定）；灰档原因机制保留；
      dtk/抖音全灰政策不变（票 06/23）
- [ ] 主工具条档位盒摘要是否随改（只报档位名 vs 带大小），grilling 定
- [ ] 测试先红后绿 + 全量 ctest 绿 + 真窗口浅深两主题验收 + 注册表快照比对
- [ ] ui.md / ADR 随改、AGENTS.md 回写

## Comments

### 2026-12-10 — 立票依据

plan.md 票 04。needs-info：format 元数据管线的耗时与形状需先探针实测 + 一轮 grilling
（列表住解析窗哪一段、与现有 TierSelect 的关系、音频档怎么显）。