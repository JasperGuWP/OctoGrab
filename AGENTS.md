# OctoGrab

兼容多个上游后端的视频聚合下载工具：只适配、不修改上游，把 yt-dlp、douyin-downloader、wx_channels_download 统一到同一个桌面界面与媒体库。

## 现状

Greenfield：尚无代码、尚未选定技术栈。本文件刻意精简，随决策落地逐节填充。

不要在此添加目录树或代码风格段落。领域词汇见 `CONTEXT.md`，已敲定的决策见 `docs/adr/`，工程约定见 `docs/agents/`。

## 命令

待首次 `/implement` 跑通真实工具链后填写：安装 / 运行 / 测试 / lint / 类型检查的确切命令，写清包管理器的准确名字。在此之前不要猜测或编造命令。

## 硬性约束

- 未经用户确认不得推送、不得强推、不得删除分支。
- 不静默重构；改动范围限于当前票。
- 不新增或升级依赖，除非票里明确要求。

新规则只在 agent 重复犯同一个错之后追加，不预先编造。

## Agent skills

### Issue tracker

Issue 与 spec 以 markdown 文件形式存放在本仓库的 `.scratch/<feature>/` 下。见 `docs/agents/issue-tracker.md`。

### Triage labels

沿用五个经典角色，标签字符串不变（`needs-triage`、`needs-info`、`ready-for-agent`、`ready-for-human`、`wontfix`）。见 `docs/agents/triage-labels.md`。

### Domain docs

单上下文：仓库根目录一个 `CONTEXT.md` 加 `docs/adr/`。见 `docs/agents/domain.md`。
