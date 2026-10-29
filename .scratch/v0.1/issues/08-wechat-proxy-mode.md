# 08 — 微信代理模式闭环

**What to build:** 微信代理纵切：微信后端状态卡一键启动代理（一次提权确认）与一键停止；监视微信后端的临时区，新产物移入库目录并以文件哈希为去重键登记；代理运行 / 停止状态可见；在微信客户端里下载的视频出现在统一媒体库。

**Blocked by:** 03 — 媒体库浏览、搜索与重启重建；07 — 供给自动化、状态卡与 cookie 内嵌引导

**Status:** done

- [x] 一键启动后代理进程运行且状态卡显示运行中
- [x] 临时区出现新文件后自动入库（规范命名 + sidecar，哈希去重键）
- [x] 一键停止后代理进程退出、系统代理恢复干净
- [x] 主接缝测试以临时目录模拟临时区验证入库路径

## Comments

开工前四个决定（2026-10-29 用户拍板，均取推荐项）：元数据走**自造文件名模板**（不上 API 补封面与源链接，契约允许缩略图长期是骨架）；出处标**无水印**并在源码与下面写明缺口；平台名 **`wxchannels`**（上游自己的平台 id；yt-dlp 没有视频号 extractor，界面上仍显示「视频号」）；验收时**卸掉本机根证书再让 OctoGrab 装回来**，以真验提权那条路。

上游事实复核（2026-10-29，v260907 源码 + 本机跑真 exe）：发行版是 **`!sunnynet` 构建**（build/goreleaser.yaml 里 sunnynet 那份被注释掉），所以 `PrepareStartPrivileges` 的自提权条件（`proxy.tun` 或 sunnynet）永不成立；**唯一的提权点在 `interceptor.Start()`**：根证书没装且没设 `skipInstallRootCert` 时它 `ShellExecuteExW("runas")` 拉一个管理员副本、**原进程立刻 `os.Exit(0)`**——那个副本与我们没有父子关系，中完整性级别杀不掉，「一键停止后代理进程退出」在首启那条路上做不到。因此 OctoGrab 一律 `skipInstallRootCert: true`，证书由自己提权跑一次 `certutil -addstore Root`（PEM 直接取自 `GET /api/proxy/certificate/status` 的响应），代理本体不提权、始终是我们的子进程。启动失败时上游打印错误后**阻塞等回车并以 0 退出**（cmd/root.go 的 `wait_for_start_failure`），所以状态一律问 `GET /api/status`，不认进程与退出码；启动后立刻 `closeWriteChannel()`，让那条失败路径能退出来当信号用。

系统代理：上游 enable/disable 走 `reg add` + `InternetSetOptionW`；disable 只把 `ProxyEnable` 置 0、**`ProxyServer` 字符串留着**，也不保存用户原有的代理。所以我们启动前快照那两个值、停止后原样写回（用户没设过就一个值都不留），停止本身是同步硬杀 + 自己复原——上游没有「整个退出」的接口。崩溃/被杀后残留的那份由启动时的 `adoptIfRunning`（问一次 API + 记下来的 pid 按 pid+进程名双重过滤 taskkill）收回来。

临时区与产物：`download.dir` 指到 `%TEMP%\octograb-staging\wechat`（与其它两个后端同一个临时区根、单独一层，免得认错 douyin 的产物）；`filenameTemplate` 换成 `{{created_at}}~{{author}}~{{title}}`——上游默认 `{{filename}}_{{spec}}` 只带标题与一个编解码标记（`spec` 是 `xWT111` 这种 FileFormat，不是分辨率），而产物没有 URL 与内容 ID，作者与日期只能靠文件名带出来。上游把渲染结果按 235 字节截断并**删掉** `<>:"/\|?*`，所以截断只吃末尾的标题。下载中是 `.tmp`/`.part`、完成时 rename 成真扩展名，于是监视认「扩展名是音视频 + 两次扫描大小没变」。去重键 = 文件内容 SHA-256 的前 16 位十六进制：上游的资源 id 形如 `export/UzFf…` 含 `/`，会被上游自己的文件名清洗删掉，经文件名带回来是有损的，拿它当键会让两条不同内容撞上。

**验收实录（2026-10-30 真窗口，computer-use）**：四条验收项逐条过。启动（证书已在）→ 卡上「代理 运行中」+ 工具条芯片转绿、注册表 `ProxyEnable=1`/`ProxyServer=127.0.0.1:2023`、进程是我们的子进程；往真临时区丢一个 `.mp4` → 约一秒后入库为 `[wxchannels] 验收样张 - 代理入库烟测 [ff6e19c59101bbbf].mp4` + 同主名 sidecar（platform/contentId/author/uploadDate/sizeBytes/出处齐全、没有 thumbnailUrl 键），临时区被清空，主屏出现该行（缩略图是骨架占位）；停止 → 进程退出、`ProxyEnable` 回 0、记的 pid 清掉。随后按约定卸掉本机根证书（用户在 UAC 上点「是」）再启动 → OctoGrab 的 certutil 提权（用户点「是」）→ 同一指纹的证书装回、代理运行中，运行时目录里不留 .cer。启动那几秒卡上显示「启动中…」（accent）；工具条芯片点进去直接滚到微信那张卡。烟测条目已删，机器状态（注册表、证书、进程）验收前后一致。

**已知缺口（写明）**：入库失败只留一条 `qWarning`（库目录不可写、磁盘满时产物留在临时区，下次启动重扫再给一次机会），界面上没有就地反馈；视频号条目没有封面与源链接（元数据只走文件名模板，这是开工前那个决定的代价）；同一条内容重复下载会产生第二条条目，而列表的行键是平台 + 内容 ID（票 03 的已知问题），两行会叠成一行——**哈希命中要不要跳过入库、以及行键怎么改，都交给票 05**，本票只把当前行为用测试记下来。

**留给 /domain-modeling**：「产物」一词在 CONTEXT.md 里已被使用（临时区、库目录两条）但没有定义成词条；`代理后端` 作为分类名出自 ADR-0002 的「代理模式」，同样没进 glossary。

ui.md 回写：屏幕骨架 7 补了芯片的另外两档（启动中 accent / 启动失败 danger）与「点进滚到微信卡」；组件归属表把 `BackendStatusCard` 标成 07 建、08 扩展。样张入库为 `ticket08-proxy-*.png` 与 `ticket08-dialog-*.png`。
