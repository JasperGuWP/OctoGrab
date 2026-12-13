# 领域文档

各工程技能在探索代码库时，应当如何消费本仓库的领域文档。

## 探索之前，先读这些

本仓库词汇表曾用名 `CONTEXT.md`；`.scratch/**/issues/` 的票面历史里出现这个名字时，指的就是根目录 `GLOSSARY.md`，不是另一份文件。

- 仓库根目录的 **`GLOSSARY.md`**，或
- 如果根目录存在 **`GLOSSARY-MAP.md`**，则读它 —— 它指向每个上下文各自的 `GLOSSARY.md`。读取与当前主题相关的那些。
- **`docs/adr/`** —— 阅读涉及你即将工作的那块区域的 ADR。在多上下文仓库中，还要查看 `src/<context>/docs/adr/` 里属于该上下文范围的决策。

如果这些文件不存在，**静默继续**。不要指出它们缺失，也不要建议提前创建。`/domain-modeling` 技能（经由 `/grill-with-docs` 与 `/improve-codebase-architecture` 触达）会在术语或决策真正被敲定时懒创建它们。

## 文件结构

单上下文仓库（多数仓库）：

```
/
├── GLOSSARY.md
├── docs/adr/
│   ├── 0001-event-sourced-orders.md
│   └── 0002-postgres-for-write-model.md
└── src/
```

多上下文仓库（根目录存在 `GLOSSARY-MAP.md`）：

```
/
├── GLOSSARY-MAP.md
├── docs/adr/                          ← 系统级决策
└── src/
    ├── ordering/
    │   ├── GLOSSARY.md
    │   └── docs/adr/                  ← 上下文专属决策
    └── billing/
        ├── GLOSSARY.md
        └── docs/adr/
```

## 使用 glossary 的词汇

当你的输出需要命名一个领域概念时（issue 标题、重构提案、假设、测试名），使用 `GLOSSARY.md` 中定义的术语。不要漂移到 glossary 明确回避的同义词。

如果你需要的概念还不在 glossary 里，那是一个信号 —— 要么你在发明这个项目不使用的语言（重新考虑），要么确实存在缺口（记下来交给 `/domain-modeling`）。

## 标记 ADR 冲突

如果你的输出与某个已有 ADR 相矛盾，显式提出来，而不是静默覆盖：

> _与 ADR-0007（event-sourced orders）矛盾 —— 但值得重新打开，因为……_
