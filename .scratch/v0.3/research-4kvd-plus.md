# 4K Video Downloader+（Plus 新版）UI 与功能调研

调研日期：2026-12-09。方法：官网产品页 / 官方 how-to / 官方 blog / 官方 Microsoft Store 列表为一手来源；评测为辅。每条标注【确证】（一手来源逐字可查）或【推测/二手】。注意：百度百科「4K Video Downloader（Jihosoft）」是另一家同名产品，本报告不采信。

## 1. 主窗口布局

- 顶部工具条最左是 **Paste Link** 按钮（绿色主按钮），点击读剪贴板并解析。【确证】https://www.4kdownload.com/howto/howto-download-youtube-playlist/13
- 工具条上有 **Smart Mode 灯泡图标开关**（窗口顶部）。【确证】https://www.4kdownload.com/-cunpg/zh-cn/video-downloader （FAQ「找到应用程序窗口顶部工具栏上的灯泡图标并切换开启」）
- 列表上方有**搜索框**（搜已下载条目）与**排序/过滤**：按名称、日期排序，按类型过滤 Video / Audio / Playlists / Channels / Subscription / All。【确证】https://www.4kdownload.com/blog/2024/12/13/why-switch-to-4k-video-downloader/
- 右侧有「显示浏览器」按钮开内置浏览器。【二手】https://blog.csdn.net/Simon_477/article/details/135074641
- 下载行显示：缩略图、标题、下载进度、文件大小、剩余时间；速度/剩余时间实时显示。【二手，多源一致】同上 CSDN + https://www.doremitech.com/4k/tutorial/how-to-use-4k-video-downloader/
- 官方称可「追踪并控制单个下载任务或整组下载文件的进度」；暂停/恢复/重试/删除的具体按钮形态官方文档未逐字描述。【确证（能力）+推测（按钮形态）】https://www.4kdownload.com/products/videodownloader-1
- 底部状态栏：左下角实时显示当日免费下载配额余量，右下角「激活（Activate）」购买入口。【二手】CSDN 同上。菜单栏含 Tools（Preferences / Check for Updates）。【确证】https://www.4kdownload.com/troubleshooting/troubleshooting-howto-fix-parsing-and-downloading-issues
- 未见「正在下载/已完成」分区证据；组织方式是单列表 + 类型过滤。【推测】

## 2. Smart Mode

- 是什么：预设下载偏好（格式、质量、字幕、目标文件夹、音轨语言），开启后应用于所有后续下载，粘贴链接即自动下载、不再逐条弹参数窗。【确证】官网 FAQ（同上）+ blog「paste it into the app … will start downloading automatically」
- 怎么开：主窗顶部灯泡开关，打开后在 Smart Mode 工具条的 Download 区设置预设；再点一次关闭。【确证】blog 同上
- 特色：可以**选操作系统（OS）代替选格式**，应用自动选该系统可播放的格式。【确证】blog + 产品页「Select your OS to save media in the format that your device supports」
- 配音音轨可在 Smart Mode 预设语言或 All Tracks。【确证】blog 同上

## 3. 解析 / 添加链接流程

- 单视频：Paste Link → 解析 → 弹参数窗（格式 / 质量 / 输出目录 / 字幕 / Audio Tracks 开关）→ Download。【确证】https://www.4kdownload.com/howto/howto-download-blocked-youtube-video/4 + blog（Manual Mode 步骤）
- 播放列表链接：解析后出选项菜单，选 **Download the Playlist**，再选格式/质量/输出目录 → Download。【确证】playlist how-to 同上
- 频道链接：二选一 **Download the Channel**（下全部现有 + 自动下未来）或 **Subscribe to the Channel**（只下未来新视频）。【确证】https://www.4kdownload.com/howto/howto-download-youtube-subscriptions-automatically/3
- 字幕分支：参数窗内 toggle「Subtitles」节，从列表选一种或多种语言。【确证】https://dev.4kdownload.com/zh-cn/howto/howto-download-youtube-subtitles
- 批量选择界面（逐条勾选/全选/反选/按类型过滤）：官方 how-to 未逐字描述，截图可见条目列表。【推测】
- 音频提取是参数窗里选 Extract Audio（MP3 等）而非独立入口。【二手】https://m.sohu.com/a/1103809222_121957789/

## 4. 功能清单

- 字幕：SRT 格式、50+ 语言，单视频/整播放列表/频道；嵌入选项在 Tools > Preferences > Advanced「如果可能，将字幕嵌入视频文件」。【确证】产品页 + https://www.4kdownload.com/zh-cn/howto/howto-create-karaoke-playlist
- 音频提取：MP3 / M4A / OGG。【确证】官网 FAQ。HQ 音频（256kbps AAC）需应用内登录 + YouTube Premium，且仅 YouTube Music 提供。【确证】https://www.4kdownload.com/buy/videodownloaderplus
- 播放列表/频道/搜索结果一键下载；Watch Later、Liked、私有列表（需登录）。【确证】产品页
- 订阅频道自动下新视频（付费）。【确证】subscriptions how-to + buy 页
- 应用内搜索 = 内置浏览器里开 YouTube 搜索并下载 top 结果（Download → Download Videos）。【确证】blog
- 内置浏览器：平台图标直达各站、可登录访问私有内容（Plus 相对旧版的核心差异）。【确证】blog + 产品页
- 代理：Tools > Preferences > **Connection** 页 > Enable Proxy 开关，类型 https / SOCKS5，Server / Port / Login / Password 四字段，关窗即保存。【确证】blocked-video how-to
- 导出/导入：全部下载导出为单个 JSON、可导入；兼容导入旧版 CSV / TXT / 4KV。【确证】产品页 + buy 页
- 同时下载数：Lite/Personal 3 条，Pro 最高 7 条。【确证】buy 页。限速设置：官方未逐字确认。【推测/二手】
- 下载完成后动作（关机/睡眠）：未找到任何官方证据。【未确证，倾向没有】
- AI 音频处理（去噪/去回声/去背景音乐/分离人声）、多语言配音音轨、3D/360° 视频。【确证】产品页 + buy 页

## 5. Preferences 设置对话框

- 入口：菜单栏 Tools > Preferences。【确证】blocked-video how-to
- 已确证的页：**General**（语言等常规项；troubleshooting 提到 General 里有解析相关选项）、**Connection**（代理，见上）、**Advanced**（字幕嵌入）。【确证】各 how-to / troubleshooting
- Notifications 独立页：旧版有、Plus 本轮未找到官方逐字证据。【推测】
- 输出目录：每次下载/Smart Mode 里选；全局默认目录在 Preferences。【推测】文件名模板：未找到官方证据。【未确证】
- 主题（浅/深色）：本轮未找到官方文档证据，需实机确认。【未确证】
- 语言：多语言界面（官网「We Speak Your Language」）；中文在 Preferences > Language 切换（二手）。YouTube 账号登录走应用内 Control Panel。【确证（登录）】troubleshooting 同上

## 6. 免费版限制与付费解锁

- 官网桌面版：免费 30 次/天 + 应用内广告；官方 FAQ 只说「有数量限制」，另提供 7 天全功能试用。【30/天为二手多源一致：wikiHow、CSDN、keepstreams；试用为确证】https://www.4kdownload.com/zh-cn/products/videodownloader-1
- Microsoft Store 版（官方列表，限制更紧，逐字确证）：免费限 10 文件/天、单播放列表 10 条、单频道 5 条、同时 2 条；付费解锁：字幕下载、搜索结果下载、订阅自动下载、私有内容、HQ 音频、CSV/XLS 导入导出、去广告、商用。https://apps.microsoft.com/detail/xp8lvtc3ltsfn3
- 价格：Lite $15/年（1 设备）、Personal $25 终身（3 设备）、Pro $45 终身（3 设备，原价 $60）；付费均解锁无限单视频/播放列表/频道/字幕/搜索结果；Pro 独享 7 并发、AI 处理、商用许可。【确证】https://www.4kdownload.com/buy/videodownloaderplus
- 对齐启示：批量/订阅/字幕是它家的付费墙功能，恰是 OctoGrab 可自由做的差异化；「每天配额」机制不必对齐。

## 7. 支持站点（对照后端覆盖面）

- 官方产品页列出：YouTube（含 Shorts/Gaming/Kids/Premium）、Vimeo、TikTok、SoundCloud、**Bilibili**、Flickr、Facebook、DailyMotion、Naver TV、Tumblr、Twitch（录播）、YouTube Gaming。【确证】产品页
- 内置浏览器可达站点另含 Niconico、Rumble、Likee。【二手】CSDN
- Instagram、Twitter/X：官网产品页未列，仅二手提及。【未确证】
- 抖音（国内）：官网未列；二手实测称 Plus 解析国内抖音链接经常失败。微信视频号：无任何支持证据。【二手/未确证】https://m.sohu.com/a/1103809222_121957789/
- 结论：OctoGrab 的 douyin-downloader / dtk / wx_channels_download 覆盖面是 4KVD+ 没有的，对齐 UI 时保留这三条后端路由即构成差异化。

## 8. 其它 UI 细节

- 托盘：关闭主窗后驻留系统托盘、右键退出（二手、且可能混旧版）。【推测】https://www.amagicsoft.com/zh/license-key-recovery/get-4k-video-downloader-plus-license-key.html
- 通知：完成通知开关未找到官方证据。【未确证】
- 多语言：官方确证（产品页语言墙）。窗口尺寸：官方无数据；Store 截图 1366×768，观感为紧凑单窗 + 大列表。【推测】
- 列表分区：无「下载中/已完成」分区证据，靠类型过滤 + 排序组织。【推测】blog

## 对改造计划的要点提示

1. 工具条形态与 OctoGrab v0.2 票 01 已高度同构（Paste Link 主按钮 + 下拉选择器），最大缺口是 **Smart Mode 开关**（预设 + 一键下载）。
2. 解析结果参数窗（格式/质量/字幕/音轨/输出目录一窗收齐）与 OctoGrab 解析窗方向一致，可补「Download the Playlist / Subscribe」式分支选项。
3. 列表行的「速度 + 剩余时间 + 配额/状态底栏」是低成本对齐项；订阅、JSON 导出导入、代理设置页是中等成本项。
4. 未确证项（主题、文件名模板、Notifications 页、完成后动作、限速）建议实机装一台 4KVD+ 核对后再定票，不凭本报告推测立项。

## 附：本机实机线索（2026-12-10 验收期发现）

用户机器装有真 4K Video Downloader+（`C:\Program Files\4K Video Downloader Plus\4kvideodownloaderplus.exe`，
票 01 真窗口验收期间在运行，窗口标题「4K Video Downloader+ 专业许可证」）。
第 5/8 节未确证项（主题切换、文件名模板、Notifications、完成后动作、限速、托盘）
后续可直接实机核对，不必另装。核对时只观察不操作其付费/账号面。