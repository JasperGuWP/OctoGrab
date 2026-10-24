# 09 — Windows 打包发布

**What to build:** Windows 发布形态：单目录发布（含 Qt 运行时）、提权 manifest、首次运行体验走查；在发布包上对五个验收闭环（YouTube 单链接、抖音默认 + 回退、抖音批量、微信代理、供给与登录态）做人工验收。

**Blocked by:** 08 — 微信代理模式闭环

**Status:** ready-for-agent

- [ ] 干净 Windows 机器上解压即运行，不要求预装 Qt 或 Python（自备 douyin-downloader 除外）
- [ ] 微信代理的提权流程在发布包上正常触发
- [ ] 五个闭环的人工验收清单全部通过并记录结果
