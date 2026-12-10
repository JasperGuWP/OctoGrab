# 4K Video Downloader+ 官方截图视觉笔记

来源：www.4kdownload.com/products/videodownloader/ 页面内嵌官方截图（2026-12-09 抓取，macOS 外观但布局与 Windows 版一致）。本目录 `off-*.png` 为原图，**仅本地留存、不入 git**（仓库无二进制先例，ui.md 亦定截图不作真相来源；.gitignore 已忽略）；克隆体缺图时按本文字笔记与来源 URL 重抓。`4kvd-*.jpg`、`4kvd-plus-*.jpg` 曾是搜索引擎误中的**其它同名产品**（旧版 4K Video Downloader 6.x、表格状「4K Downloader」、Sync、vokoscreenNG），不作参考，已删。

## 主窗（off-1.3d9e432b.png，Smart Mode 开）

- **单行工具条**，从左到右：
  1. 绿色实心「Paste Link」主按钮（带链接图标）；
  2. **Smart Mode 开关**（灯泡图标 Switch，开=绿）；
  3. 四组「灰标签 + 黑值 + ▾」**内联文字式下拉**（不是盒子）：`Download Video ▾`、`Quality Best ▾`、`Format Auto ▾`、`Save to Downloads ▾`；
  4. 右端：设置齿轮、订阅图标（带数字徽章）。
- **第二行 tab 栏**：All / Video / Audio / Playlists / Channels / Subscriptions（选中项绿色下划线）；右端 `5 items` 计数、搜索图标、排序图标。
- **列表行**：缩略图（约 88×50，中央叠半透明播放钮）+ 标题（一行）+ 元数据行 `13:24 · 70,2 MB · MP4 · 1080p · 30fps · Marques Brownlee`（时长·大小·封装·分辨率·帧率·作者，全用 `·` 分隔）。选中行整行浅色底+黄描边。播放列表行：叠层缩略图 + `9 videos · 123,5 MB` + 行尾右箭头（点进展开）。
- **底部常驻内置浏览器条**：home / 后退 / 前进 / URL 输入框（带清除×）/ Go 按钮。
- 无左侧栏、无菜单栏；列表通栏。

## Smart Mode 关（off-2.e2f9de0f.png）

- 四组下拉**整体消失**，工具条只剩 Paste Link + 灰开关 + 一句灰字提示「Enable Smart Mode to download links in one click」。
- 即：Smart Mode 开 = 工具条参数常驻、粘贴即按参数直下；关 = 每次粘贴弹「Download Video」对话框现场选参数。

## 内置浏览器 / 应用内搜索（off-2.e2f9de0f.png、off-3.fa44ea7c.png）

- 底部浏览器条可**向上展开成大面板**（顶部中央有个 ▾ 收起钮）：真网页视图（截图里是 YouTube 搜索结果页），地址栏变「Search by keywords」+ Search 钮；空态给服务图标阵（YouTube、SoundCloud、Facebook、Vimeo、TikTok、Twitch、Dailymotion、Bilibili 等）+「Select the service below and enter your search query」。
- 浏览到可下载页面时右下角浮出**绿色胶囊「Download ↓」按钮** + 绿色圆形×关闭钮。

## 「Download Video」解析对话框（off-4.fe93fa5e.png，模态）

- 标题「Download Video」+ 右上×。
- 头部：缩略图 + 视频标题 + 时长 + 右侧复制链接图标。
- 两个并排下拉：**Download**（Video/Audio/…）与 **Container**（MP4/…）。
- 参数行：`Quality ⓘ`、`Codec Auto ▾`、`Frame Rate Highest ▾`、右端 `Subtitles None ▾`。
- **质量单选列表**（核心差异点）：每行 = 单选钮 + 档位名（4K/2K/1080p/1080p…）+ `MP4 · AV01 · AAC` + `30fps` + 右对齐**预估文件大小**（421,6 MB）。同分辨率不同编码各占一行。
- 底行：文件名输入框（带文件夹图标改目录）+ Cancel + 绿色 Download。

## 与 OctoGrab 现状的即时对照（详见改造计划）

- 我们的工具条是「盒子式」下拉（88px 定宽政策），4KVD+ 是内联文字式；我们多一个「解析后自动下载」勾选框，4KVD+ 用 Smart Mode 开关表达同一语义但更强（开着时连对话框都不弹）。
- 我们的 tab 是 全部/视频/音频/已处理（库分类），4KVD+ 是 All/Video/Audio/Playlists/Channels/Subscriptions（多了合集与订阅维度）。
- 我们元数据行缺：文件大小（下载前预估）、分辨率、帧率；作者已有。
- 我们把解析结果放独立解析窗（ADR-0011 明确否掉模态弹窗），4KVD+ 单条用模态「Download Video」对话框——**这是定案冲突点，对齐需用户拍板**。
- 4KVD+ 的质量选择带每档编码/帧率/预估大小，我们的档位下拉只有档位名+灰态原因。
- 内置浏览器、应用内搜索、订阅：我们 Out of Scope（ui.md 明确不做右侧栏/内置浏览器）。