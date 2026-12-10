# 08 — 设置窗「连接」类：下载代理 + 并发数 + 限速

**What to build:** 设置窗加第六类「连接」：下载代理（https/SOCKS5，地址/端口/账号/密码，
对齐 4KVD+ Preferences>Connection）、同时下载数（现固定 3，可调）、限速（yt-dlp --limit-rate）。
下载代理只作用于 yt-dlp 下载进程，与微信系统代理（抓包用）互不干扰——边界写进卡面说明。

**Blocked by:** 无

**Status:** ready-for-agent

- [ ] 设置窗第六类 NavItem + CategoryPage（照 v0.2 票 02 形状）；QSettings 持久化
      （密码明文照 dtk key 先例，卡面注明）
- [ ] yt-dlp --proxy/--limit-rate 接线；并发上限进服务层队列（现硬编码 3 收进配置）
- [ ] 代理测试连接按钮（照 dtk 卡先例）可选，grilling 定
- [ ] 抖音/微信/dtk 路不受下载代理影响（各自上游机制），卡面说明如实
- [ ] 测试先红后绿 + 全量 ctest 绿 + 真窗口浅深两主题验收 + 注册表快照比对
- [ ] ui.md 骨架 6 五类→六类、AGENTS.md 回写

## Comments

### 2026-12-10 — 立票依据

plan.md F6/F7/F8，用户 D4 勾选。限速在 4KVD+ 未确证（旧版有），照做不照抄。