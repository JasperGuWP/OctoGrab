# 11 — 供给更新被上游单次间歇故障打死，且失败时状态卡把可用的旧副本标成「不可用」

**What to build:** 两件事，同一条故障链上的两个缺口。D1：`BackendProvisioner` 的传输是单次定生死——
上游 GitHub 边缘回一次 504（或 37MB 下到一半断一次），整次更新就判失败，用户只能自己再点一次。
给传输失败加有界重试：瞬时错误（5xx、408、429 与传输层错误）最多重试 2 次、带退避；永久错误
（其余 4xx）不重试。D2：更新失败后，状态卡把磁盘上还在、还能用的旧托管副本标成红色「不可用」
（截图实测：wx 卡「不可用」却还亮着「启动代理」）。Failed 且托管副本在时，芯片该说「可用」、
失败句以警告色调留在原处、主按钮留「更新」——yt-dlp 卡非托管分支早已写明这个原则
（backendstatusmodel.cpp：「芯片说'可用'是真的，那句话是警告也是真的」），wx 卡与 yt-dlp 托管分支照齐。

**Blocked by:** 无

**Status:** done

- [x] 瞬时传输失败自动重试（≤2 次、带退避），任一次成功即正常装成；重试期间卡上仍是在飞态
- [x] 永久错误（如 HTTP 404）不重试，直接 Failed
- [x] 重试耗尽仍 Failed，失败文案与现在一致（`<出了什么>。<你可以怎么办>` 两句）
- [x] Failed 且托管副本在：wx 卡与 yt-dlp 托管分支芯片「可用」、失败句转警告、按钮「更新」；
      Failed 且副本不在：维持「不可用」+「下载」
- [x] 回归测试：tst_provisioning 假 HttpTransfer 接缝覆盖 重试后成功 / 重试耗尽 / 404 不重试；
      tst_backendstatus 覆盖 Failed 两种摆法

## Comments

### 2026-11-08 — 用户报「微信视频号下载后端无法更新」，诊断闭合

症状：wx 卡先显示「有新版本 v261106」，点「更新」后变「不可用 / 没能从上游取到
wx_channels_download。检查网络之后再试一次。」，按钮变「下载」。

证据链（均在本机实测）：

- 代码路径本身没错：资产名命中 `pickReleaseAsset` 第一谓词（`wx_video_download_safe_*_windows_x86_64.zip`），
  URL、UA、重定向策略都对。
- 同一小时内同一资产 URL 三态交替：GitHub 边缘真 504（带 `X-GitHub-Request-Id`）、16–18s/1KB 的
  极慢成功、37MB 干净完成 21s——链路间歇坏，不是死。yt-dlp 同宿主资产对照同样 504，排除 wx 特异性；
  githubstatus.com 无进行中事故；`api.github.com` 全程 200（所以「有新版本」能显示）。
- 应用代码路径真网 harness（.local/wxprobe，链 provisioning.cpp + networktransfer.cpp 跑
  `install(WxChannelsDownload)`）3/3 绿、9–25s 装成 v261106：Qt 网络栈与更新逻辑均无缺陷。
- 结论：用户点「更新」落在 504 窗口里；`NetworkTransfer` 单次请求无重试，一次 504 就是屏上硬失败。
  环境间歇是触发器，无重试是放大器——D1 修放大器。
- D2 同场发现：`fail()` 保留 executablePath（旧副本在），但 `stateForSupply` 把 Failed 一律映射成
  「不可用」，wx 卡不区分「副本不在」与「副本活着、只是这次更新失败」；yt-dlp 卡非托管分支有正确
  先例，托管分支同样漏。

处置：D1 重试落在 `BackendProvisioner`（假 HttpTransfer 接缝可测；`NetworkTransfer` 的 QNAM 不注入、
无接缝，重试放 provisioner 才锁得住）。瞬时性判定认 `NetworkTransfer` 产的机器可读错误前缀
（`HTTP <status>`），传输层错误一律视为瞬时。退避毫秒数走构造参数默认值，测试注小值免拖慢套件。

### 2026-11-08 — 落地：重试落在 provisioner，徽章两卡照齐；全量 ctest 12/12

D1：`BackendProvisioner` 的 finished 处理里，瞬时错误（`isTransientTransferError`：5xx / 408 / 429
/ 一切传输层错误）按 1x、3x 退避重试至多 2 次，重试期间 job 保持在飞、卡上停在检查中 / 下载中；
查发行版与下载资产两个阶段各有一份预算（进下载时清零）。永久错误一次就认输。
顺带修了词汇生产者：4xx/5xx 时 `QNetworkReply::error()` 也非零，原先 errorString 分支会把状态码
吞掉、"HTTP <status>" 在真实现里永远不产出——现在拿得到状态码就报状态码，拿不到才报传输层错误串。
退避毫秒走构造参数（默认 2000），测试注 1ms。

D2：`backendstatusmodel` 里 wx 卡与 yt-dlp 托管分支，Failed 且托管副本在 → 芯片「可用」+
`detailIsWarning`（QML 已按 severeFg 渲染警告色）+ 按钮「更新」；副本不在维持「不可用」+「下载」。

验证：tst_provisioning 新增 4 条（重试后成功 / 重试耗尽 3 次 / 404 不重试 / 错误词汇），
tst_backendstatus 新增 1 条（Failed 两种摆法 × 两卡）；全量 ctest 12/12。
真网复验：.local/wxprobe harness（链 provisioning + networktransfer 跑真 install）两次绿，
其中一次实测跨过一段 13s 的链路停顿自愈完成（20s 装成 v261106）——正是 D1 要兜的那类窗口。
