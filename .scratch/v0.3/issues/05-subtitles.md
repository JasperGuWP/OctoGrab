# 05 — 字幕下载（SRT，多语言，可选嵌入）

**What to build:** yt-dlp 路支持字幕下载：语言选择（解析窗/设置窗入口立票时定）、
SRT 落库目录、可选嵌入（ffmpeg mux，复用转换接缝）；字幕文件与媒体同主名命名约定、
删除联动。4KVD+ 的付费墙功能我们免费做。其它后端无字幕能力则整体缺席（不装样子）。

**Blocked by:** 无

**Status:** ready-for-agent

- [ ] yt-dlp --write-subs/--sub-langs/--convert-subs srt；语言候选来自解析元数据
      （subtitles/automatic_captions 键），无字幕的条目不显入口
- [ ] 字幕文件命名约定（同主名 .<lang>.srt）+ 删除三件/四件联动（票 20 契约扩展）
- [ ] 嵌入开关（设置窗）：ffmpeg mux 进容器，失败保留外挂字幕 + notice（照票 22 失败政策）
- [ ] sidecar 记录字幕语言清单（重建可发现）；音频条目不参与
- [ ] 测试先红后绿（假 yt-dlp 夹具）+ 全量 ctest 绿 + 真窗口验收 + 注册表快照比对
- [ ] ui.md / CONTEXT.md / AGENTS.md 随改

## Comments

### 2026-12-10 — 立票依据

plan.md F1，用户 D4 勾选。仅 yt-dlp 路；自动字幕（automatic_captions）是否收、
默认语言策略，实现前一轮 grilling。