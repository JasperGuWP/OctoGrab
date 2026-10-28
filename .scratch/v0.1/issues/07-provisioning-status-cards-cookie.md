# 07 — 供给自动化、状态卡与 cookie 内嵌引导

**What to build:** 后端供给与登录态纵切：首次运行自动拉取并升级 yt-dlp 与微信后端的单文件二进制；设置页每后端一张状态卡（版本 / 可用性 / 登录态）；douyin-downloader 自备目录的环境检测与缺失指引；状态卡内嵌 cookie 登录子流程（提供可见终端窗口）；登录态过期导致的失败提示指向修复入口。

**Blocked by:** 04 — 路由表、抖音默认、失败回退与出处

**Status:** done

- [x] 干净环境首次运行后 yt-dlp 与微信后端可用，状态卡显示版本
- [x] 指向无效 douyin 目录时状态卡给出明确的缺失项指引
- [x] 点击「登录 / 刷新 cookie」能拉起上游工具并完成登录态更新
- [x] 登录态过期导致失败时，提示中包含修复入口
- [x] 升级检查能发现并应用上游新版本

## Comments

开工前四个决定（2026-10-28 用户拍板，均取推荐项）：douyin 缺项**只给可复制命令、不代跑**（ADR-0003 的理由不变）；首次拉取约 60MB **先弹一次确认**，拒绝就记住、之后卡片上各自给「下载」；**一次做完不拆票**；为验正向路径 **clone 一份 douyin-downloader 到 `build/douyin-upstream`**（不入库，venv 与依赖也装在里面）。

上游事实复核（2026-10-28，ADR-0003 写"单文件二进制"只对 yt-dlp 成立）：wx_channels_download 的 Windows 资产是 **zip**（内含 `wx_video_download.exe` + 上游自带的 config.yaml），且有两个变体——选**未压缩的 `_safe_` 版**：UPX 打包的可执行文件常被杀软误报，而这个后端还要提权装证书，被隔离就整条路断掉，37MB 换掉这个失败模式划算。解包用系统自带的 **bsdtar**（`%SystemRoot%\System32\tar.exe`），且必须按系统目录找：PATH 上 Git/MSYS 的 GNU tar 既解不了 zip，还会把 `C:` 当远程主机名（实测报 `Cannot connect to C: resolve failed`）。douyin 的 cookie 登录命令是 `python -m tools.cookie_fetcher --config config.yml`（上游 README 核实）。

登录终端是**生成的 .bat + `CREATE_NEW_CONSOLE`**：`QProcess::startDetached` 默认带 `CREATE_NO_WINDOW`，那样终端根本不出现，而登录是扫码交互、看不见终端就没法登录。bat 落在临时目录、结尾 `pause`，不往用户自备目录里写文件（那棵树对 OctoGrab 是只读的）。

**已知缺口（没做，写明）**：yt-dlp 解析抖音要 cookie，而 douyin 那份 `config/cookies.json` 现在只喂给 douyin-downloader 自己。把 cookies.json 转成 Netscape 格式经 `--cookies` 喂给 yt-dlp 是真正的修法，但那是抖音纵切（票 04）的形状改动，不在本票范围；失败原因里把这条边界如实写出来了（"那份登录态暂时只供它自己下载用"），不给走不通的指引。同理，「完成登录态更新」只验到终端拉起、上游工具开跑并停住——扫码要人，机器验不了。

**探针踩到的环境坑**：chromium 的落点不能让 python 自己读 `LOCALAPPDATA` 拼——自动化拉起的进程环境里没有这个变量（实测把装好的 chromium 报成没装），改由 C++ 用 `QStandardPaths::GenericDataLocation` 算出同一条路径显式注入 `PLAYWRIGHT_BROWSERS_PATH`，用户自己设过就不覆盖。另一个真窗口抓到的显示缺口：生效路径是覆盖值时，托管副本的下载进度原先在卡上完全看不见（芯片一直说"可用"），已修。

设置键新增：`library/directory`（票 02 刻意只留默认值，本票补读侧与写侧）、`appearance/themeMode`（0 跟随 / 1 浅 / 2 深）、`route/<platform>`（存后端名不存下标，与 sidecar 同一个理由）、`provisioning/declined`。`backend/ytdlp/executablePath` 与 `backend/douyin/directory` 降为**覆盖**：空值时 yt-dlp 走「托管副本 → PATH」，douyin 走未配置。生效顺序是 设置项 → 环境变量 → 托管副本 → PATH，托管副本排在 PATH 之前是刻意的：PATH 上可能是包管理器的 shim，排在前面会让升级检查永远兑现不到实际用的那一份。

托管落点全项目只有一处推导（`provisioning::defaultBackendRoot()`，实测落在 `%LOCALAPPDATA%\OctoGrab\OctoGrab\backends\<后端名>`），为日后"统一后端根目录"那个决定留的改点；库目录不进这个根。

验收实录（2026-10-29 真窗口，computer-use）：首次运行确认对话框 → 两个托管副本真从上游发行页下载落盘（yt-dlp.exe 字节数与资产表一致；wx 的 zip 解出 exe 与上游 config.yaml、zip 本身删掉、清单写入 v260907）；中途 yt-dlp 一次下载失败，失败态 + 可读原因 + 重试如设计工作，重试成功；无效目录给「目录不对」+ 一句总述 + 出错路径，不堆无意义缺失项；真 clone 上版本 2.0.0、venv 解释器、依赖 9 个装齐、缺项只列缺的（命令块与探针结论逐条对上，`uv venv` + `uv pip install -r requirements.txt` 实测可跑通）；cookie 终端真拉起并停住；粘抖音链接解析失败时主屏内联那句指向设置页 douyin 卡；主题三态整页即时生效；把清单改成 2026.10.21 后「检查后端更新」报有新版本 2026.10.26、点「更新」真替换并回写清单。
