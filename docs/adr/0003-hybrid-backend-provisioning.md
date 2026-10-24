# 后端供给采用混合式：单文件后端自动供给，douyin-downloader 用户自备

yt-dlp 与 wx_channels_download 都是单文件二进制，由 OctoGrab 捆绑或首次运行自动拉取并自动升级；douyin-downloader 需要 Python 3.9+、pip 依赖与 Playwright chromium，且依赖一次交互式 cookie 登录，因此由用户自备，在设置中指向其目录，OctoGrab 只检测环境与版本并给出指引。

理由：为 douyin-downloader 维护一个嵌入式 Python 环境，等于把上游的依赖变动与风控问题变成 OctoGrab 自己的运维负担，且「一键捆绑」许下的是兑现不了的承诺。被否决的替代方案：全部捆绑（安装包过大、升级负担）、全部用户自备（与开箱即用的目标相反）、全部自动装配（替用户维护 Python 环境不可持续）。
