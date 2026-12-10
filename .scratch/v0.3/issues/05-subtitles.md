# 05 — 字幕下载（SRT，多语言，可选嵌入）

**What to build:** yt-dlp 路支持字幕下载：语言选择（解析窗/设置窗入口立票时定）、
SRT 落库目录、可选嵌入（ffmpeg mux，复用转换接缝）；字幕文件与媒体同主名命名约定、
删除联动。4KVD+ 的付费墙功能我们免费做。其它后端无字幕能力则整体缺席（不装样子）。

**Blocked by:** 无

**Status:** done

- [x] yt-dlp --write-subs/--sub-langs/--convert-subs srt；语言候选来自解析元数据
      （subtitles/automatic_captions 键），无字幕的条目不显入口
- [x] 字幕文件命名约定（同主名 .<lang>.srt）+ 删除三件/四件联动（票 20 契约扩展）
- [x] 嵌入开关（设置窗）：ffmpeg mux 进容器，失败保留外挂字幕 + notice（照票 22 失败政策）
- [x] sidecar 记录字幕语言清单（重建可发现）；音频条目不参与
- [x] 测试先红后绿（假 yt-dlp 夹具）+ 全量 ctest 绿 + 真窗口验收 + 注册表快照比对
- [x] ui.md / CONTEXT.md / AGENTS.md 随改

## Comments

### 2026-12-10 — 立票依据

plan.md F1，用户 D4 勾选。仅 yt-dlp 路；自动字幕（automatic_captions）是否收、
默认语言策略，实现前一轮 grilling。

### 2026-12-10 — 实现前 grilling 六问定案（用户逐问拍板）

1. **入口**：解析窗工具条加「字幕」内联下拉（可勾选多语言菜单，候选 = 待挑条目
   人工字幕的并集，逐条下载各取所有、缺的静默跳过）；设置窗 yt-dlp 类加 Smart Mode
   字幕预设三档「不下载 / 中文+英文 / 全部可用语言」，直下时按预设取所有。
   主窗工具条不加字幕盒（解析前语言未知，不装样子）。
2. **只收人工字幕**：automatic_captions 整段无视；只有自动字幕的视频入口整体缺席。
   将来要收再立扩展票。
3. **默认不下载**：解析窗初始零勾选（不继承设置预设），设置预设默认「不下载」。
4. **嵌入成功后保留外挂 srt**：删除联动统一管四件+。
5. **MP4/MKV 才嵌**（MP4 转 mov_text、MKV 流复制 srt）；其它容器（如保持原样的
   webm 源）外挂照留、不起 ffmpeg、不发 notice——能力缺席不是失败。
6. **显示**：菜单项「友好名 (代码)」如「中文 (zh-Hans)」，认不出的代码原样显
   （照票 04 编码友好名先例）；盒面摘要收缩：0 勾→「不下载」、1 勾→友好名、
   ≥2 勾→「N 种语言」。

实现层推论（照既有先例，随定案一并确认）：

- 字幕产物不成库条目：DownloadOutcome 加附件上报路径，适配器从临时区收 srt
  随产物报给服务层。
- 嵌入复用票 22 转换队列：ConversionJob 扩展带字幕列表，一次 ffmpeg 完成转换+嵌入；
  「保持原样」但需嵌入时也走队列（remux 带字幕输入）。ffmpeg 缺失时嵌入开关灰掉 +
  原因 tooltip（照格式盒先例）。
- 重试继承派发时的字幕选择（照票 04 pinTierFormats 先例，领走时记下、不事后反推）。
- 预设「中文+英文」= --sub-langs "zh.*,en.*" 取所有；「全部可用语言」= 该条全部
  人工字幕语言。
- 整批无字幕时下拉整体隐藏；单条无字幕同理。
- 探针先行：probe-04 那条视频 subtitles/automatic_captions 两键都空，实现前另找
  一条带人工字幕的视频实测 subtitles 键结构。

### 2026-12-10 — 探针实测（probe-05/）

- Big Buck Bunny（aqz-KE-bpKQ）：subtitles 空、automatic_captions 157 种——
  「只收人工」下它整体缺席，正好是缺席路夹具。
- TED「Do schools kill creativity?」（iG9CE55wbtY）：人工字幕 64 种，代码形如
  zh-CN / zh-TW / en / fr-CA / pt-BR（不是 zh-Hans）；每语言条目带 name 字段
  （英文名，如 English）与 ext 列表（json3/srv1-3/ttml/srt/vtt）。
- 真下字幕（--skip-download --write-subs --sub-langs "zh.*,en.*" --convert-subs srt）：
  glob 匹配 zh-CN/zh-TW/en 三种；产物命名 %(id)s.<lang>.srt，转换后原 vtt 自动删。
  证据住 probe-05/dump.json 与 probe-05/subs/。

### 2026-12-10 — 落地记

形状照六问定案。管线：ytdlp::subtitleLanguagesFromInfo（subtitles 键排序，auto 无视）住
entryFromInfo 零新增进程；subtitleArguments 空清单零参数（既有下载参数零回归）；
downloadArguments 第七参带字幕；适配器完成后按 stagedSubtitleFiles 纯函数（命名约定
%(id)s.<lang>.srt）从临时区文件名认附件，随 DownloadArtifact.subtitleFiles 上报——
附件不成库条目。MediaEntry 三字段分工：subtitleCandidates（解析候选，记忆only）、
requestedSubtitles（派发点名，记忆only，重试继承）、subtitleLanguages（库里实际有，
sidecar 持久化）。入库 MediaLibrary::ingest 第四参搬附件成同主名 .<lang>.srt（搬不动
只丢那一件不连坐媒体；sidecar 写失败连字幕一起退回不留孤儿），sidecar 键
subtitleLanguages 空清单整段省略，重建读回；remove 照 jpg 先例尽力删 srt。
嵌入：ConversionJob.subtitlePaths，MediaTranscoder remux/transcode 显式 -map 全源流与
逐条字幕输入（默认选择只挑一条字幕轨）、MP4 -c:s mov_text / MKV srt、语言标签
subtitleLanguageTag（ISO 639-2/T 常见表 + 地区变体归基础语言，认不出不写）；
modeFor 第四参 withSubtitles 把 Untouched 升 Remux；startAfterProbe 输出容器在
Keep+字幕时跟源（containerSuffix(Keep) 是空串）。服务层 beginIngest 判定：
嵌入开+有字幕+最终封装 MP4/MKV → 保持原样也进队列；收不下 srt 静默缺席；
ffmpeg 缺失照票 22 失败路（外挂照留+notice）。AppSession：subtitleSelection 会话态
新批清零、subtitleRequestsFor=勾选∩候选（音频空）、maybeSmartModeDownload 按
ytdlp::subtitleRequestForPreset 展开、takeEntries 随领走行记 requestedSubtitles、
设置键 download/subtitlePreset（存名字）与 download/embedSubtitles。
界面：SubtitleSelect 首建（领域层）——内联外壳照 FormatSelect，弹层自管 T.Popup+
ItemDelegate（Menu/ComboBox 项点击自带关闭语义与多选冲突；真窗口实测 MenuItem.trigger
后 callLater 重开与退出补间竞态：契约短暂可见、真窗口终态已关，故弃 Menu 路线）；
delegate 显式 Keys.onEscapePressed（真窗口抓默认 closePolicy 焦点在项上时 Esc 不生效）；
弹层宽 FontMetrics 度量最宽项兜底。设置窗 yt-dlp 类字幕节：预设盒子下拉+嵌入 Switch
（ffmpeg 缺失 enabled 灰+原因可见细行，不用 tooltip——设置页有地方把话说全）。

测试先红后绿：tst_ytdlpadapter +5、tst_applicationservice +10、tst_mediatranscoder +5
（含保持原样+字幕真队列假 ffmpeg 一纵切）、tst_entrylist +1、视觉契约 +2、
样张 +2/主题（expected 54→58）；夹具 youtube-watch-subtitles.json 裁自 probe-05 真实
TED 输出（人工四语、自动只留 fr 使误收自动字幕的实现露馅）。全量 ctest 16/16。
途中修两处测试期望错（modeFor 跟随源 vp9→MP4 本就是 Remux；样张 expected 54 是两主题
总数每主题 +2 应加 4）。

真窗口验收（隔离库 build/accept-05-lib，验后整删）：浅色解析窗字幕下拉 39 语并集、
勾 en+zh-CN 弹层不关、摘要「2 种语言」、外点关；单条下载入库五件齐（mp4+en/zh-CN srt+
jpg+sidecar），sidecar subtitleLanguages=[en,zh-CN]，ffprobe 无字幕轨（嵌入关尊重）；
删除确认框后五件全清；设置卡预设中文+英文+嵌入开（深色下亦验）；Smart Mode 直下不开窗、
入库 ffprobe 四条 mov_text（eng/zho/zho/zho，语言标签对）、外挂四语保留（zh.* 命中
CN/Hans/TW）、sidecar 四语；BBB（仅自动字幕）解析窗工具条无字幕盒；已在库重粘报
「没有新条目」；深色设置卡/解析窗/弹层/主窗正确；Esc 关弹层成立。注册表终态与基线
IDENTICAL（验收新建 download/smartMode、download/subtitlePreset、download/embedSubtitles、
library/directory 删净，tier/quality 复原 original）；剪贴板清空（原内容不可知，如实记）。
如实记：原生目录选择框受用户输入法干扰 type_text/set_value 注入乱码（「文件夹名无效」），
改注册表写隔离库重启（键名 library/directory，曾误写 download/library 已删净含空壳键）；
Windows.Graphics.Capture 偶留旧帧——Esc 后 a11y 已空但截图仍显弹层，外点触发重绘复核
确认逻辑已关；重试继承与钉死同走 takeEntries 接缝，另按票 04 watcher recipe 真验（见下）。

文档：ui.md 骨架 1 补字幕段 / 骨架 16 设置字幕节 / 弹层节补自管理由 / 组件表
+SubtitleSelect 与 ResolveWindow 修订 / 批量节补勾选∩候选；CONTEXT.md +外挂字幕/
嵌入字幕/字幕预设三词条；AGENTS.md 现状行回写；不立新 ADR（照票 01–04 先例）。
提交：a25f2e9（2026-12-10 用户指令「提交」，未推送）。

### 2026-12-10 — code-review 两轴与修后补验

Standards 轴无硬违规；修两条判断性：字幕文件名取语言三处散落统一为
medialibrary 的 subtitleLanguageFromFileName（入库/转换器共用，+矩阵测试）；
「MP4/MKV 收得下 srt」知识双写下沉 format.h containerAcceptsSrt（服务层判定复用，
转换器只挑编码）。留观四条有据（语言显示名/ISO 标签分表、beginIngest 参数簇、
音频门禁一行两写、tierchoices 收编非档位显示函数照票 04 留观先例）。
Spec 轴修三条：① 源容器自带字幕轨时 -map 0 全收使输出字幕流序源轨在前，语言标签
按探针计数偏移（ProbeInfo.subtitleStreamCount），转码路显式 -map 0:s? 保留源轨不静默丢
（+偏移矩阵与探针计数测试）；② MKV 改 -c:s copy 兑现定案「流复制」措辞；③ 勾选候选
判据下沉 core subtitleRequestsForSelection（照 smartModeRequests 可测先例，+矩阵测试）。
音频门禁（subtitleSelectVisible 含类型）真窗口抓出通知缺陷：visible 只绑
subtitleSelectionChanged，切类型不发 → setMediaType / refreshTierSupport 改档分支 /
adoptDefaultTier 三处补发。

补验（真窗口，照票 04 watcher recipe）：新批清零真验（勾 4 种后重粘同链接摘要回
「不下载」）；重试继承真验（Robinson 86MB 下载中按 --no-simulate 特征杀进程造失败态，
行内重试后入库恰 en+zh-CN、sidecar 同——预设 None 反证不继承则零字幕）；音频门禁
修后真验（切音频字幕盒整体缺席、切回视频回来）。途中如实记：17MB 视频下载秒级完成
杀不到（源 h264 走快路径），换 86MB 视频才有杀窗；computer-use 截图缓存每次输入后
失效且偶留旧帧，坐标必须每动作前重取状态并看新图（曾复用旧坐标误勾 vi/pt-PT，
以落盘文件与摘要为真相纠正）；app 后台任务 600s 默认超时曾中断验收一次（改长超时重启）；
非模态解析窗盖在主窗行上会 intercept 删除点击（先藏窗再删）；第二轮清场时 before.reg
已随首轮删除，改 reg query 逐键核终态与基线一致（票 03 同款口径）。
修后全量 ctest 16/16。