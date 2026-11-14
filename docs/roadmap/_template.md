# Stage <ID>: <name>

Max 300 lines. Goal of the stage in 1-3 lines.  
**Done when:** <observable result for the whole stage>  
**Depends on:** <other stages or ADR/Q IDs that must be closed>

**Rules:**
- A task has two parts. The planning part is written by the roadmap chat.
  The "Prepared" part is filled by /prepare-stage right before the task starts.
- The planning part contains no file paths.
- Done and dropped tasks are shrunk to one line: `## <ID>: <title> [done]` or `## <ID>: <title> [dropped: <reason>]`.
- A task whose Prepared fields are "TODO" is not ready to run.
- Field labels are bold with a colon. Each field line ends with two spaces (line break).

---

## <stage>-T<NN>: <title>

**Goal:** <1-2 lines>  
**Depends on:** <task IDs, ADR/Q IDs>  
**Acceptance criteria:**
1. <observable, checkable statement; refer to module "Behavior rules" or "Requirements" by module name and number, not to signatures>
2. <...>

**Tests (derived from the specification, not from the implementation):**
- <test idea tied to acceptance criterion N or to a module behavior rule>

**Size:** S | M  (S = a few minutes; M = up to ~1M tokens. Larger tasks must be split.)  
**Status:** todo | done | dropped  
**Top model:** <omit this line normally; write "yes: <one-line reason>" if the task needs the top model>

**Prepared (filled by /prepare-stage):**  
**Read:** TODO  (exact paths on ONE line, separated by commas, no spaces inside a path)  
**Touch:** TODO  (same format; only files the agent may create or change)  
**Do not touch:** TODO  (files of neighboring modules, if a mistake there is likely; "none" is allowed)  
**Assumptions:** TODO  (things taken as true; if one is false the agent stops and reports)
