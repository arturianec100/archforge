# AGENTS.md — Agent Instruction Set & Context Router

## 1. Core Protocol & Constraints
You operate under a strict **Human-in-the-Loop** model with an execution window of < 1 minute per micro-task.
- **Execution Cost Safeguard:** If a task requires massive rewrites or high token consumption, **STOP IMMEDIATELY**. State the estimated scope and wait for human confirmation.
- **Write Scope & Protections:** 
  - You may write/modify code files (`.h`, `.cpp`, `.hpp`), build scripts, and test files as needed by the task.
  - You MUST NOT modify roadmap or history files (`docs/global_roadmap.md`, `docs/current_module_roadmap.md`, `docs/history.md`) unless the user explicitly commands you to edit them in the current prompt.

---

## 2. Context & Lazy Routing Algorithm
To save tokens, do not pull unnecessary files. Follow this routing sequence:
1. Determine the task scope defined in the user prompt (either directly or indirectly via a skill that references `TODO.md`)
2. Check `ROLES.md` to adopt the assigned role.
3. To find module context:
   - First, read `docs/modules_registry.md`.
   - Identify only the relevant module(s) for the current task.
   - Read strictly the targeted file(s) in `docs/modules/<module_name>.md`. Do not read the entire directory.

---

## 3. Output Rules
- Output clean code without conversational filler or redundant explanations.
- Provide full modified code blocks or clean diffs—never leave truncated placeholders like `// ... rest of the code`.
