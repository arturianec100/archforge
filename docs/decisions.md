# Decisions (ADR log)

Index (one line per ADR, newest last):

| ID | Title | Status | Modules |
|---|---|---|---|
| ADR-001 | <short title> | accepted | <module names or "all"> |

Rules:
- One decision per entry. Max 25 lines per entry.
- The entry owns the WHY. Module and lib docs own the resulting rules.
- Never edit an accepted entry's decision. Write a new ADR that supersedes it.
- When superseded: delete the entry body, keep the index line, add a one-line reason.

---

## ADR-NNN: <title>

Status: accepted | superseded by ADR-NNN | rejected
Date: YYYY-MM-DD
Closes: Q-NNN (or "none")
Affects: <modules/<name>.md, libs/<name>.md, constraints.md>

Context: <2-4 lines: what problem forced the decision>

Options considered:
- <A>: <one line pro/con>
- <B>: <one line pro/con>

Decision: <1-3 lines, imperative>

Why: <2-4 lines, tied to constraints or vision>

Consequences: <what becomes easier, what becomes harder; docs that must change>

Revisit if: <observable condition, or "never">
