# Open questions

Rules:
- One question per entry. Max 8 lines.
- A "candidate" choice from the stack lives here until an ADR accepts it.
- When decided: delete the entry and write an ADR that says "Closes: Q-NNN".
- IDs are never reused.

---

### Q-NNN: <question as one sentence>
Asked: YYYY-MM-DD
Blocks: <roadmap tasks, modules, or "nothing yet">
Options: <A> / <B> / <C>
How to decide: <experiment, measurement, or "human choice"> and what result picks which option
Leaning: <option or "none">

---

### Q-001: What is the real usable context of our free agent models?
Asked: 2026-11-11
Blocks: the context budget in docs/README.md ("Context for agents")
Options: keep 15k/25k / raise / lower
How to decide: run one fixed task with 10k, 25k and 50k of "Read" content on each model;
count how often it breaks a hard rule or misses an acceptance criterion
Leaning: none
