# 09 — 行内暂停/恢复（先探后端续传能力）

**What to build:** 对齐 4KVD+ 的行内暂停/恢复。第一步是探针：实测各后端子进程的
暂停语义（yt-dlp 断点续传 .part 可行性；douyin/wechat/dtk 大概率只能杀进程=取消）。
能力不齐按后端灰掉暂停钮（照灰档原因机制），不装作全能。

**Blocked by:** 无（探针先行，实现形状随探针结果 grilling）

**Status:** done

- [x] 探针报告：四后端各自暂停/续传实测结论（进程信号 vs 杀+重启 vs 不支持），落 Comments
- [x] 支持路：行内暂停/恢复钮（下载中态那一格的动作扩展），暂停态是一态不是失败
      （ui.md 取消不是失败先例）；续传失败如实走失败态
- [x] 不支持路：暂停钮灰掉 + 原因 tooltip（interactive 机制，票 22 先例）
- [x] 测试先红后绿 + 全量 ctest 绿 + 真窗口验收 + 注册表快照比对；ui.md 条目行密度随改

## Comments

### 2026-12-10 — 立票依据

plan.md U8，用户 D4 勾选。needs-info：探针结论决定票的实际形状，
若只有 yt-dlp 路能做，向用户确认是否仍值得做（灰掉三路的观感代价）。

### 2026-12-11 — 探针报告（四后端暂停/续传实测）

证据住 `.scratch/v0.3/probe-09/`（`probe_ytdlp.py` + kill/suspend 两路 stdout/stderr 日志，
大媒体产物验后整删）。yt-dlp 2026.12.06、托管副本真跑、Windows 10。

**结论：只有 yt-dlp 路能做暂停/恢复，其余三路只能取消或不支持。**

#### yt-dlp —— 支持（两种机制都实测成立）

- **杀进程 + 同参重启（推荐）**：`QProcess::kill`（Windows = TerminateProcess）杀在下载中途，
  临时区留 `.part`；同参重启 yt-dlp **原生续传**——`kill-run2.stdout` 第 6 行
  `[download] Resuming download at byte 525307`，首条进度从 526331 起跳（非从 0 重下），
  下满 1300631 → FixupM4a 修容器 → `.result` 写出，rc=0、产物完整。
  这是 yt-dlp 默认 `--continue` 行为，无需额外参数。
- **挂起进程 + 恢复（NtSuspendProcess/NtResumeProcess）**：挂起 30s 两调用均返回 0，
  恢复后 `suspend-run.stdout` 进度**单调连续** 1024→166871→…→1300631，**无 Resuming 行、无重起**
  ——30s 内服务端 TCP 未超时断连，从冻结点无缝续下，rc=0、产物完整。
- **推荐杀+重启**，理由：① 暂停即杀进程→**让出并发名额**（挂起 keeps 进程活着、占着名额）；
  ② 不依赖服务端 TCP 空闲超时（挂起 30s 成立，但更长暂停可能断连重起、甚至重试穷尽失败）；
  ③ `.part` 续传是 yt-dlp 文档化可靠特性；④ 状态模型简单（暂停=无进程+盘上 .part，恢复=重新入队）。
  挂起的额外隐患：NtSuspendProcess 只冻父进程线程、**不冻 ffmpeg 合并子进程**，合并中途挂起会失控；
  且 Windows 专属、不可移植。
- **合并格式 caveat**：`-f 160+139` 这类多流合并，若恰好杀在 ffmpeg 合并中途会留中间态不一致
  （首轮污染探针见过合并时 `WinError 2` 找不到已删的分流文件）。合并窗口很窄（remux 秒级），
  实现期恢复重跑整条命令即可自愈，但需测试覆盖「合并中途暂停」这一边界。

#### douyin-downloader —— 无续传，杀进程 = 整批取消

- 上游 `storage/file_manager.py:download_file` 永远 `aiofiles.open(tmp, "wb")` 截断写（:468），
  任何中断（含 CancelledError）都 `tmp_path.unlink(missing_ok=True)` 删半截 .tmp（:447/394/398/456）；
  Range 请求（`downloader_base.py:1334` `bytes=0-0`）只用于探原画地址与总大小，
  `_complete_content_range_size` 要求 `start==0 && end+1==total`（:415）——**只接受全长 206、拒绝部分续传**。
- 我方适配器每次 run 前 `QDir(runDirectory).removeRecursively()`（`douyinadapter.cpp:186`）清目录，
  重启从零开始。且 douyin 是**一个 Python 子进程下整批**（主页链接一次 run 落 N 条），
  没有逐条进程——杀进程 = 取消整批，不是暂停单条。

#### 微信视频号 —— 无从暂停

- MITM 代理模式（ADR-0002，`wechatadapter.h:41`）：下载发生在**微信 PC 客户端内部**，
  适配器只监视临时区认写完的产物（`QFileSystemWatcher`），**没有逐条下载进程可控**。
  唯一的杠杆是起停整个代理（影响所有下载、且需要写回系统代理注册表），不是行内暂停。

#### dtk —— 无暂停，只有取消（DELETE）

- 服务端下载（票 23，ADR-0015）：`POST /downloads` → dtk **服务器**下载 → 轮询 → 取回文件。
  本地暂停无意义（服务器照下不止）。票 23 实测记载 dtk 有 `DELETE /tasks/{id}` 与
  `DELETE /downloads/{id}`（**取消**端点，本仓库未接），**无 pause 端点**；
  服务端状态机 queued/running/done/partial/failed/cancelled 无 paused 态。
- 本地取回是单次 QNAM GET 把整个文件读进内存（`dtkadapter.cpp:491` `response.body`）再写盘，
  非流式、不可续传。

#### 对实现形状的含义（待 grilling 定案）

- 暂停/恢复**只在 yt-dlp 路成立**。douyin/微信/dtk 三路的暂停钮按后端灰掉 + 原因 tooltip
  （照票 22 灰掉盒 interactive 机制、票 06 灰档原因先例），不装作全能。
- 机制建议杀+重启：暂停=杀进程留 .part + 行转「已暂停」态（一态不是失败，照 ui.md 状态与反馈 5
  「取消不是失败」先例）+ 让出并发名额；恢复=同参重新入队，yt-dlp 原生续传。
- 现状澄清：plan.md U8「只有取消」不准确——**当前并无行内取消钮**（EntryRow 下载中态只显速度文字，
  适配器接口无 cancel/pause 动作）。本票若要暂停/恢复，需新建适配器取消接缝与行内动作。
- 观感代价：三路灰掉暂停钮，用户可能困惑「为何这条能暂停那条不能」——原因 tooltip 要说清
  （如「此后端不支持断点续传」）。是否仍值得做，向用户确认。

### 2026-12-11 — grilling 八问定案（用户拍板）

1. **做，三路灰掉**：yt-dlp 行给暂停/恢复/取消；douyin/微信/dtk 三路暂停+取消钮灰掉 +
   原因 tooltip（照票面意图与票 22 灰掉盒 interactive 机制）。暂停最有价值的大文件长下载正是 yt-dlp 路。
2. **机制 = 杀+重启**：暂停 = `QProcess::kill` 留 .part + 行转「已暂停」态 + 让出并发名额；
   恢复 = 同参重新入队，yt-dlp 原生 `--continue` 续传（实证 `Resuming download at byte 525307`）。
   不用挂起（占名额、长暂停可能断连、不冻 ffmpeg 合并子进程、Windows 专属）。
3. **暂停态 = 会话态，重启即散**：照既有在飞行模型（待下载/排队/下载中/失败都会话态）。
   暂停只本次会话内可恢复；.part 留临时区无害（重粘同链下载自然续上）。零新增持久化。
4. **行内摆位 = 速度旁加暂停钮**：下载中态速度文字 + 暂停 IconButton（Segoe MDL2 E769，
   Theme 新增 `iconPause`）并排常驻显形（照库行三钮「不悬停才显形」先例）；新增已暂停态
   进度条冻结当前百分比、速度文字换「已暂停」、动作区显「恢复」Primary Button（位置照下载/重试不变）。
5. **同建取消三件套**：取消 = 杀进程 + 删 .part + 行回未下载态（不标红、不写失败原因，
   照 ui.md 状态与反馈 5「取消不是失败」）。下载中态暂停 + 取消两钮，已暂停态恢复 + 取消。
   共享杀进程接缝顺势建；否则已暂停下载无法主动放弃。
6. **取消只 yt-dlp**：与暂停同范围、矩阵一致（三路暂停 + 取消都灰）。douyin 杀整批语义不同、
   微信无从取消、dtk 需接 DELETE 端点——各自独立机制票，本票不顺手扩。
7. **恢复路照既有先例**：恢复 = 重新入队等名额（照下载派发，尊重并发上限，不立即起进程）；
   续传失败照既有失败态（标红 + 原因 + 重试钮，重试再续传），不新造失败态；
   取消不确认（非破坏性，行回未下载态可重下；删除库条目才确认）。
8. **不立新 ADR**（照票 01–08 UI 先例）：本票是 UI 交互 + yt-dlp 原生续传能力的接缝，
   杀+重启是上游原生行为、会话态照既有在飞行模型，非新架构决策。文档随改：
   ui.md 条目行密度 + 状态与反馈（新增暂停态、取消态落地）、CONTEXT.md +暂停/恢复/取消词条、
   AGENTS.md 现状回写。

**实现期需覆盖的边界**：合并格式（`-f 160+139`）恰杀在 ffmpeg 合并中途的中间态自愈
（探针首轮见过 `WinError 2`，合并窗口窄、恢复重跑整条命令自愈，需测试覆盖）；
灰掉原因 tooltip 文案（暂停「此后端不支持断点续传」、取消「此后端暂不支持取消」）；
测试先红后绿 + 全量 ctest + 真窗口浅深两主题验收 + 注册表快照比对（照票面）。

### 2026-12-11 — 落地记

**形状**（照八问定案）：`BackendAdapter` 新增 `canPauseDownloads()`（默认 false）与
`cancelDownload(platform, contentId, discardStagedFiles)`（杀进程共享接缝；被杀进程
进度/完成/失败事件全吞，状态迁移归服务层）。yt-dlp 适配器登记在飞下载进程
（键 = `dedupeKey` 重载，票 07 下沉先例），kill 打标记、finished 认标记吞事件；
取消的删净推迟到 finished 之后退避重试（200ms 首发、800ms 步进共五轮）——真窗口
抓到 Windows 句柄释放比退出通知晚（200ms 时 .part 还锁着）；重试带代际守卫
（代际记在取消那一刻的进程属性上，finished 迟到时新下载已递增也不误删新产物，
红测试复现「取消后立刻重下、新下载走完关句柄被残留重试删掉」时序）。
服务层 `m_paused` 暂停账 + pause/resume/cancel 三动作三信号（pause 先摘账再杀 +
pumpQueue 让名额；resume 同参入队等名额承诺原样继承；cancel 在飞/已暂停两路），
摘账形状 peek/take helper 与 takeRunning 同源。`EntryListModel` 新增 `paused` 态
（进度冻结、清速度、不可勾、sync 留住）与 `pauseSupported` 角色（能力表由
AppSession 从适配器注入，模型不内置后端行为）；取消回 `pending` 不标红。
UI：下载中态速度 + 暂停 E769 + 取消 E711 并排常驻；已暂停态「已暂停」+ 恢复主按钮
（位置照下载/重试）+ 取消；三路灰掉走 IconButton 同票扩展的 `interactive` + `hint`
（票 22 先例；按压缩放也跟 interactive）。零新增持久化、不立新 ADR。

**测试**：tst_ytdlpadapter +7（stagedFilesForContent 纯函数矩阵；假 yt-dlp 真进程：
暂停静默留 .part / 取消删净相邻 ID 不误删 / 同参重启续传走完 / 合并中途暂停恢复自愈 /
无进程取消删文件 / 重下代际守卫）；tst_applicationservice +9（让名额 / 恢复等名额继承
承诺 / 恢复入库 / 取消两路 / 不支持拒绝 / 未知键 / 排队不适用 / 暂停账跨换批存活）；
tst_entrylist +7（冻结 / 不可勾 + 跨 sync 存活 / 恢复回排队 / 取消回未下载 / 库行拒收 /
暂停只认下载中 / pauseSupported 随出处与覆盖）；视觉契约 +2（行三形 + IconButton
interactive/hint）+ E769/E711 码点钉死（两族栅格化比对验字形）；样张 +2/主题
（expected 66→70）。全量 ctest 17/17。

**真窗口验收**（浅深两主题，隔离库 build/accept-09-lib 验后整删）：下载中三件套常驻；
暂停冻结 + .part 留盘 + 进程杀；恢复回排队再续传（500K 限速下剩 2.5MB 约 5s 补完，
全量重下需 15s——续传而非重下实锤）；取消下载中/已暂停两路回未下载、临时区删净；
限速 100K 共存实测 100.0 KB/s；转换入库 / 重粘已在库开「没有新条目」窗 / 主题活绑 /
重启库持久与会话态散 / 档位会话语义全无回归。修复后针对性复验（第二轮隔离库
accept-09b-lib 验后整删）：暂停、恢复、取消（下载中态）三动作在修复构建上各自
真窗口再过，取消删净复验 0 残留。注册表终态与基线逐字
IDENTICAL（download 空壳键删净）；剪贴板清空（原内容不可知如实记）。

**如实记**：① 灰掉原因 tooltip 的真鼠标悬停真窗口未抓到——douyin 单条 run 秒败无
下载中窗口、本机无主页链接可起整批 run；由视觉契约（enabled+interactive+原因文案+
点击拦截）+ 样张 + 票 22 interactive 真窗口先例覆盖。② 合并中途杀的孤儿 ffmpeg
子进程局限：QProcess::kill 只杀 yt-dlp 父进程，ffmpeg 子进程可能续写合并产物——
暂停路靠恢复重跑整条命令自愈（测试覆盖中间态），取消路的删净不保证对孤儿重写
（窄窗口、留盘无害照定案 3）；不建进程树杀（超出本票）。③ 自动化点击在行重排/
速度文字宽度变化下有 stale 坐标误点（验收操作噪声，非产品缺陷；状态机语义由
单元测试钉死）。④ 粘贴入口读的是活剪贴板：用户活跃机器上 Set-Clipboard 与点击
之间可能被用户自己的复制覆盖，第二轮有一条非预期条目（用户剪贴板内容）进了
隔离库下载——验后随隔离库整删、其临时区产物单独删净，未碰用户库与用户旧残留；
非产品缺陷（粘贴读活剪贴板是 v0.2 票 01 定案语义）。

**code-review 两轴**：Standards 无硬违规，修四条判断性（processKey 下沉 dedupeKey
重载 / 摘账形状 peek/take 共享 / stagedSubtitleFiles 改 stagedFilesForContent 过滤 /
IconButton 按压门跟 interactive）+ 陈旧注释两处（「五个取值」→八、删净轮数）；
留观两条有先例背书（hint tooltip 第四份拷贝照仓库控件自管政策、能力表三适配器
列表无公开枚举可用）。Spec 修真缺陷一条（discard 代际守卫，先红后绿）+ 孤儿 ffmpeg
局限记本落地记；AGENTS.md / ui.md / CONTEXT.md 随改。

提交：31bdaf8（2026-12-13 /implement 指令提交，未推送）。