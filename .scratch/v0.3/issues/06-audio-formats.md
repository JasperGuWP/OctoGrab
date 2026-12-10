# 06 — 音频输出格式核对补齐（MP3/M4A/OGG）

**What to build:** 核对现有音频类型的输出格式，对齐 4KVD+ 的 MP3/M4A/OGG 三选；
缺的格式经票 22 转换队列补齐（ffmpeg 已托管），格式选择入口与格式盒（FormatSelect）
的关系立票时定（音频时封装子菜单换音频格式 vs 独立菜单）。

**Blocked by:** 无

**Status:** ready-for-agent

- [ ] 现状核对：音频档下载产物实际封装/编码（yt-dlp bestaudio 原样 or 已转 MP3），如实记录
- [ ] MP3/M4A/OGG 可选；默认政策 grilling 定（保持原样 vs MP3）
- [ ] 复用转换队列与行内转换两态；失败保留原文件 + notice（票 22 政策）
- [ ] 测试先红后绿 + 全量 ctest 绿 + 真窗口验收 + 注册表快照比对；文档随改

## Comments

### 2026-12-10 — 立票依据

plan.md F2，用户 D4 隐含（音频提取是 4KVD+ 核心功能之一，现状已有音频类型，补齐成本低）。