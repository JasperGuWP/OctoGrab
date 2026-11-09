# 13 — 供给链路国内直连 GitHub 不稳：探测定首选域名，原生与镜像运行时互为备份

**What to build:** 按 ADR-0008 把供给的两条链路接进 `BackendProvisioner`。启动时对
youtube.com:443 做一次异步 TCP 探测（2 秒超时，做成可注入接缝，测试不真连网），通 → 原生域名
优先，不通/超时 → `gh-proxy.com` 前缀镜像优先；供给的首批网络请求等探测出结果再发，探测结果只管
本次会话。运行时两域名互为备份：任一域名的票 11 重试预算耗尽即切到另一边并给一份全新预算；
原生的永久 4xx 直接 fail（上游真话），镜像的永久 4xx 触发切原生（代理的话不可信）。镜像拼法
`https://gh-proxy.com/<完整原生URL>`，api 与资产同一规则。界面零露出：状态卡文案不变，域名切换
只进日志。

**Blocked by:** 无（在票 11 的重试机制之上叠加）

**Status:** done

- [x] 探测通 → 查发行版与下载资产都打原生域名；探测不通/超时 → 都打镜像前缀 URL（假探测 + 假 HttpTransfer 断言 URL）
- [x] 探测未完成时触发的供给请求压到探测出结果后才发（installMissing 与探测的赛跑有确定顺序）
- [x] 原生域名瞬时错误重试耗尽 → 切镜像、全新预算，切换后任一次成功即正常装成
- [x] 原生永久 4xx → 直接 Failed，不切镜像
- [x] 镜像永久 4xx → 切原生再来一轮；原生的裁决是终审（含原生优先→已切镜像后镜像再答永久的情形）
- [x] 两边预算都耗尽 → Failed，失败文案与现在一致（`<出了什么>。<你可以怎么办>` 两句）
- [x] 下载阶段同样适用以上全部（换域名后从 0% 重下，进度条不回退语义不变）
- [x] 全量 ctest 绿

## Comments

### 2026-11-09 — grilling 定案

决策过程见 ADR-0008（含被否决的替代方案与信任账）。关键事实（本机实测）：
`gh-proxy.com` 能代理 api.github.com（200 + 完整 JSON）；代理返回的 JSON 里
`browser_download_url` 不改写、仍是原生 github.com，所以走镜像时资产 URL 由我们自己拼前缀；
前缀 + releases/download URL 返回 200 带 Content-Length（代理内部跟 302，我们不用管重定向）。
探测目标选 youtube.com 而非 api.github.com：票 11 实测国内 api.github.com 常通、坏的是资产
下载那条边，探它等于永远答「通」。

### 2026-11-09 — 落地：探测定序 + 双链路互备；tst_provisioning 34/34、全量 ctest 12/12、真网双绿

接缝：`LinkProbe`（core，与 `HttpTransfer` 同侧）；真实现在 `linkprobe.cpp` 的 `TcpLinkProbe`
（QTcpSocket connect youtube.com:443、2 秒超时、恰好落地一次），测试注入 `FakeProbe` 不真连网。
`BackendProvisioner` 构造多收一个 `LinkProbe *probe`（默认空 = 老行为：原生优先、不门控）；
探测没出结果前 `startReleaseQuery` 把启动请求压进 `m_pendingStarts`（同后端合并、装优先于查），
`finished(nativeReachable)` 到达时按序补发。URL 由 `linkUrl(usingMirror, native)` 统一拼，
镜像前缀在 `mirrorUrl` 一处。

换链路裁决抽成纯函数 `shouldSwitchDomain(onNative, transient, switchCount)`（与
`isTransientTransferError` 同风格、直接单测）：只有原生的永久错误是终局；镜像的永久错误永远回
原生终审；瞬时烧完换去没试过的一边。`Job::switchCount` 封顶 2、第二跳必落原生，杜绝乒乓。
换链路即清零 attempts（全新预算），下载阶段换链路从 0% 重下、进度条不回退；清单 `sourceUrl`
与资产名仍取原生 URL（出处记的是上游，不是链路）。界面零露出，切换只进 `qWarning`。

code-review 抓到并已修的真缺陷：原 `domainSwitched` 单 bool 下，原生优先→瞬时烧完切镜像后，
镜像再答永久 4xx 会被当终局直接 Failed，违反「只有原生的永久错误是永久的」——改用 `switchCount`
计数后镜像永久永远能回原生。回归测试 `mirrorPermanentErrorAfterSwitchStillReturnsToNative` 锁住。

验证：tst_provisioning 新增/改写 9 条（镜像拼法、探测通/不通定序、门控压发与合并、瞬时耗尽切镜像
成功、原生永久不切、镜像永久回原生、切换后再回原生终审、纯函数裁决表、两边耗尽 Failed），34/34；
全量 ctest 12/12。真网 harness（.local/wxprobe，不入库）双绿：镜像优先真装成 yt-dlp 2026.10.26
（gh-proxy 当时约 20KB/s、536s 完成，慢但通）、真 TcpLinkProbe 答 nativeReachable=1 且原生查更新
拿到版本号。
