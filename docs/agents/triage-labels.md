# Triage 标签

各技能用五个经典 triage 角色来表述。本文件把这些角色映射到本仓库 issue tracker 中实际使用的标签字符串。

| mattpocock/skills 中的标签 | 我们 tracker 中的标签 | 含义                           |
| -------------------------- | --------------------- | ------------------------------ |
| `needs-triage`             | `needs-triage`        | 维护者需要评估这个 issue       |
| `needs-info`               | `needs-info`          | 等待提出者补充更多信息         |
| `ready-for-agent`          | `ready-for-agent`     | 已完整定义，可交给 AFK agent   |
| `ready-for-human`          | `ready-for-human`     | 需要由人来实现                 |
| `wontfix`                  | `wontfix`             | 不会处理                       |

当技能提到某个角色（例如「打上 AFK-ready 的 triage 标签」）时，使用上表中对应的标签字符串。

上表是 triage 角色，不含闭合态。本仓库票面落地收口后置 `Status: done`（形状、测试、验收与如实记写进票面落地记），它不是角色字符串，技能问「这张票怎么关闭」时用它，不再套用表里五个值。wayfinding 子票另有 `claimed` / `resolved`，见 `issue-tracker.md`。

若要匹配你实际使用的词表，直接编辑右侧那一列。
