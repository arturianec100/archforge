---
name: task-todo
description: Execute the primary task defined in TODO.md or the user prompt.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---

# Task Execution Skill

## Procedure
1. **Target Identification:**
   - Locate the target task description from `TODO.md` (or directly from the prompt if specified).
2. **Role & Guidelines Activation:**
   - Identify the appropriate operational role in `ROLES.md`.
3. **Implementation:**
   - Execute the requested task (code generation, refactoring, documentation, configuration, etc.).
   - **Do NOT generate tests** unless explicitly requested in the task description.
   - Do NOT edit roadmap or history files (`docs/global_roadmap.md`, `docs/current_module_roadmap.md`, `docs/history.md`) unless explicitly instructed.

## Output Rules
- Provide clean, production-ready deliverables without fluff or truncated placeholders.
