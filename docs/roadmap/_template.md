# Stage <stage>: <name>

Max 150 lines. Goal of the stage in 1-3 lines.
Done when: <observable result for the whole stage>
Depends on: <other stages or ADR/Q IDs that must be closed>
Checked against: <commit hash of docs and headers this stage was last checked against>

Rules:
- Done and dropped tasks are shrunk to one line: ID, title, commit hash or reason.
- A task without "Read" and "Touch" is not ready to run.
---

## <stage>-T<NN>: <title>

Goal: <1-2 lines>
Read: <exact paths on ONE line, separated by commas, no spaces inside a path>
Touch: <exact paths on ONE line, same format; only files the agent may create or change>
Do not touch: <files of neighboring modules, if a mistake there is likely>
Depends on: <task IDs>
Assumptions: <things taken as true; if one is false the agent stops and reports>

Acceptance criteria:
1. <observable, checkable statement>
2. <...>

Tests (derived from the specification, not from the implementation):
- <test idea tied to acceptance criterion N or to a module behavior rule>

Report: default (see AGENTS.md). Write something here only to override it.
Size: S | M   (S = a few minutes; M = up to ~1M tokens. Larger tasks must be split.)
Status: todo | done | dropped
