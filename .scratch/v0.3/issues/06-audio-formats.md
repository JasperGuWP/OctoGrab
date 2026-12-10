# 06 — 音频输出格式核对补齐（MP3/M4A/OGG）

**What to build:** 核对现有音频类型的输出格式，对齐 4KVD+ 的 MP3/M4A/OGG 三选；
缺的格式经票 22 转换队列补齐（ffmpeg 已托管），格式选择入口与格式盒（FormatSelect）
的关系立票时定（音频时封装子菜单换音频格式 vs 独立菜单）。

**Blocked by:** 无

**Status:** done

- [x] 现状核对：音频档下载产物实际封装/编码（yt-dlp bestaudio 原样 or 已转 MP3），如实记录
- [x] MP3/M4A/OGG 可选；默认政策 grilling 定（保持原样 vs MP3）
- [x] 复用转换队列与行内转换两态；失败保留原文件 + notice（票 22 政策）
- [x] 测试先红后绿 + 全量 ctest 绿 + 真窗口验收 + 注册表快照比对；文档随改

## Comments

### 2026-12-10 — 立票依据

plan.md F2，用户 D4 隐含（音频提取是 4KVD+ 核心功能之一，现状已有音频类型，补齐成本低）。

### 2026-12-10 — 现状核对（会话实测代码，checklist 第 1 条）

- 音频下载参数只有 `-f bestaudio/best`（ytdlpoutput.cpp formatSelector），**无** `-x`/`--audio-format`——产物源封装原样（YouTube 通常 m4a/AAC 或 webm/Opus，随站点浮动），不转 MP3。
- 票 22 转换队列明确排除音频（applicationservice.cpp beginIngest 注释「音频不参与」）；FormatSelect 类型=音频整颗灰 + tooltip 原因（会话层 refreshFormatSupport 叠加，类型原因优先于缺 ffmpeg）。
- MediaTranscoder 现只有视频向枚举（ContainerFormat Keep/MP4/MKV × 编码 跟随源/H.264/H.265）；audioCopyable 只管视频里的音频流。
- 其它后端：抖音/dtk 音频类型整灰（「只下视频作品」，无音频条目）；微信路按扩展名可产出音频条目（wechatoutput.cpp isAudioSuffix）。
- 4KVD+ 证据（research-4kvd-plus.md 已确证）：MP3/M4A/OGG 三选住 Extract Audio；HQ 256kbps AAC 是 Premium 付费墙（照票 05 先例不对齐付费部分）。OGG 产物编码未实机确证。

### 2026-12-10 — grilling 八问定案（用户逐问确认）

1. **入口形状 = FormatSelect 换菜单**：类型=音频时同一颗「格式」内联下拉不再灰掉，菜单换音频单级四项「保持原样 / MP3 / M4A / OGG」（无子菜单），盒面摘要显当前音频格式；类型=视频时现有两级子菜单一字不动。不新增独立控件（工具条空间优先偏好；4KVD+ 也是同一格式入口选 Extract Audio，本工具无模态参数窗，类型=音频已等价于选 Extract Audio）。
2. **默认 = 保持原样**：默认不转换、源封装原样入库，与现状行为零变化，照票 22「默认保持原样、选了才转」政策线；缺 ffmpeg 机器上音频下载照常可用。不对齐 4KVD+ 默认 MP3（产品取向不同）。
3. **转换接缝 = 下载侧零改动 + 票 22 队列**：yt-dlp 照旧 bestaudio/best，不加 -x/--audio-format；产物入库前走票 22 串行转换队列，MediaTranscoder 扩音频转换模式（-vn + 音频编码器）。行内等待转换/转换中两态、失败保留原文件 + notice、收下时快照、30 分钟超时全照票 22 零新政策。**反转票 22「音频不参与转换」条款，ADR-0014 随修订**；队列与探针要认识纯音频产物（无视频流）。
4. **流复制政策 = 源装得下就不转**：源编码=目标编码且容器装得下 → Untouched 不起 ffmpeg（或仅 remux 换壳）；编码不同才真转码。照 modeFor 三态判定哲学，避免有损→有损二次损失。
5. **OGG 装 Vorbis**：对齐 4KVD+ 语义与老设备兼容取向；Opus 源→Vorbis 是二次有损转码（如实接受），源本 Vorbis 才流复制。要保真有保持原样与 M4A（AAC 源流复制）两条路。
6. **质量 = 单档固定值，无码率 UI**：MP3 = LAME VBR V0（-q:a 0，约 245kbps）；M4A = AAC 192kbps；OGG = Vorbis -q:a 6（约 192kbps）。码率选择将来独立票，本票不做。
7. **后端边界 = 入库接缝统一**：微信音频产物同样按当前音频格式选择转换（转换是本地 ffmpeg 能力、后端无关，照票 22 三条后端路统一先例）；抖音/dtk 无音频条目天然缺席。不照票 05 仅 yt-dlp 路（那是上游能力缺席，本票不是）。
8. **持久化与作用域（五条全过）**：① 独立 QSettings 键（如 download/audioFormat，默认保持原样），与视频格式选择互不覆盖，类型来回切各自记住；② 收下时快照、后改不影响在飞与排队、重试继承派发承诺（照票 22/04/05 takeEntries 先例）；③ Smart Mode 直下继承工具条音频格式预设（照票 03）；④ 混批各管各：音频条目用音频格式选择、视频条目用视频格式选择，同批两选择并存派发；⑤ 缺 ffmpeg 音频菜单整颗灰 + tooltip 原因照 formatSupport 叠加机制，「类型=音频」灰掉原因退役。

### 2026-12-10 — 落地记（会话实测）

**形状**：core/format.h 加 `AudioFormat { Keep, Mp3, M4a, Ogg }` + 名字/后缀/探针编码名助手；
`MediaEntry.requestedAudioFormat`（`std::optional<AudioFormat>`，记忆only 派发承诺，engaged = 这次下载是音频）；
`ConversionJob.audioFormat`（engaged = 音频任务）。MediaTranscoder 加 `audioModeFor`（保持原样不动；
源编码=目标编码且容器装得下不动、仅封装不符换壳、编码不同真转码；探针失败保守转码）、
`audioRemuxArguments`（`-vn -c:a copy`）、`audioTranscodeArguments`（MP3=libmp3lame `-q:a 0` /
M4A=aac `-b:a 192k` / OGG=libvorbis `-q:a 6`）；parseProbe 认逗号封装名列表（mp4/m4a 家族、
matroska,webm、mp3、ogg），m4a 与 mp4 同家族名时按源扩展名认出 m4a；startAfterProbe/startConvert 音频分支。
ApplicationService 加 `setAudioFormat`（全局，微信路快照）+ beginIngest 音频分支（承诺优先、退全局；
Keep 直入、缺 ffmpeg/失败保留原文件+notice），视频路一字不动；进队列统一接缝抽 `queueConversion`
（记账+排队通知含载体行镜像+入队，视频/音频共用）。formatchoices 加音频四项表；AppSession 加
`formatAudioMode/Index/Labels`、`setFormatAudio`、独立键 `download/audioFormat`、派发点落承诺
（downloadSelected/downloadBatchRow/maybeSmartModeDownload）、takeEntries 记下、重试继承（download(row)
不覆写）、类型切换发 formatChanged（setMediaType/adoptDefaultTier/refreshTierSupport）、
refreshFormatSupport 退役「音频不参与转换」原因。FormatSelect.qml 两份 Menu（视频两级子菜单 /
音频单级四项）按 audioMode 切换生效、共用弹层几何；Main/ResolveWindow 接线。

**测试（先红后绿）**：tst_mediatranscoder +7（音频名字往返 / audioModeFor 矩阵 / remux -vn copy /
三格式转码配方 / 逗号封装名映射 / 真队列音频转码验命令行 -vn -c:a libmp3lame -q:a 0 与进度 /
m4a 源判不动不起 ffmpeg）；tst_applicationservice +9（承诺进队列 / Keep 跳过视频格式 / 音频档视频条目
走音频格式 / 成功入库 mp3 / 失败保留原文件+notice / 缺 ffmpeg / 微信全局音频格式 / 混批双格式并存 /
承诺优先全局）；tst_entrylist +1（音频四项表双向）；视觉契约 +1（音频单级菜单四项无子菜单 + 切回视频
两级子菜单契约不动）；样张 +2/主题（expected 58→62）。全量 ctest 16/16 绿。

**真窗口验收（浅深两主题，隔离库 build/accept-06-lib 验后整删）**：
- 浅色：类型切音频 → 格式盒不再灰、盒面「保持原样」（音频默认）；点开单级四项「保持原样(勾)/MP3/M4A/OGG」
  无子菜单；选 MP3 盒面显 MP3；Smart Mode 开粘 YouTube 单条（jNQXAC9IVRw）直下不开窗，
  入库产物 ffprobe 验 `codec_name=mp3`、纯音频流、format_name=mp3、duration 19s（真 ffmpeg 转换闭环成立）；
  切回视频格式盒显 MP4（视频选择独立记住，定案 8①）。
- 深色（themeMode=2 重启验，运行中窗口不响应注册表主题切换照旧）：音频菜单四项深色渲染正确、MP3 打勾；
  重启后 audioFormat=mp3 读回（持久化跨重启成立）、库从盘重建出 mp3 条目。
- 注册表：`download/audioFormat=mp3` 新键合法持久、`format/container=mp4` 不变（独立键）；
  清场后终态与基线 `diff -q` IDENTICAL（themeMode 复原 0、验收新建的 download/library 空壳键删净）。

**如实记**：① 音频档下载视频条目的入库 sidecar `mediaType` 仍是 `video`（条目分类按解析时的 mediaType，
音频档下载不改分类）——这是票 22 之前就有的行为，本票只改输出格式不改分类，非回归；是否要把音频档产物
归到音频分类是独立的产品决定，不在本票范围。② 剪贴板验收后清空，原内容不可知。③ 真窗口一次类型下拉
element_index 点击落错项（索引与视觉序不一致），改坐标点击纠正，以盒面摘要与注册表为真相复核。
④ 行内「等待转换/转换中 x%」两态由自动化（假转换器/假 ffmpeg 真队列）覆盖，真窗口该条下载秒级完成
未及截到转换中间态（19s 音频转码极快），两态接线与票 22 同一条路（conversionQueued/Progressed 媒体类型无关）。

**文档**：ui.md 骨架 13 重写（音频单级菜单）/ 骨架 1 与组件表 FormatSelect 随记、CONTEXT.md +音频格式词条
与格式/钉死校准、ADR-0014 修订段（反转音频不参与）、AGENTS.md 现状回写、不立新 ADR。

**提交**：3246984（2026-12-10 /implement 指令「提交」，未推送），票面 Status 与本落地记随收口。