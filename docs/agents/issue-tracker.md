# Issue tracker：本地 Markdown

本仓库的 issue 与 spec（spec 也就是 PRD）以 markdown 文件形式存放在 `.scratch/`。

## 约定

- 一个 feature 一个目录：`.scratch/<feature-slug>/`
- spec 是 `.scratch/<feature-slug>/spec.md`
- 实现票一票一个文件：`.scratch/<feature-slug>/issues/<NN>-<slug>.md`，从 `01` 开始编号 —— 绝不写成一个合并的 tickets 文件
- triage 状态记录为每个 issue 文件顶部附近的 `Status:` 行（角色字符串见 `triage-labels.md`）
- 评论与对话历史追加到文件底部的 `## Comments` 标题之下

## 当技能说「发布到 issue tracker」

在 `.scratch/<feature-slug>/` 下新建文件（目录不存在就创建）。

## 当技能说「取回相关的票」

读取被引用路径的文件。用户通常会直接给出路径或 issue 编号。

## Wayfinding 操作

由 `/wayfinder` 使用。**地图**是一个文件，每张票对应一个**子**文件。

- **地图**：`.scratch/<effort>/map.md` —— 正文包含 Notes / Decisions-so-far / Fog 三部分。
- **子票**：`.scratch/<effort>/issues/NN-<slug>.md`，从 `01` 编号，正文写明要回答的问题。`Type:` 行记录票的类型（`research`/`prototype`/`grilling`/`task`）；`Status:` 行记录 `claimed`/`resolved`。
- **阻塞**：顶部附近的 `Blocked by: NN, NN` 行。当它列出的每个文件都为 `resolved` 时，这张票解除阻塞。
- **Frontier**：扫描 `.scratch/<effort>/issues/`，找出未关闭、未阻塞、未认领的文件；编号最小者优先。
- **认领**：开始任何工作之前，先置 `Status: claimed` 并保存。
- **解决**：把答案追加到 `## Answer` 标题之下，置 `Status: resolved`，然后把上下文指针（要点 + 链接）追加到 `map.md` 的 Decisions-so-far。
