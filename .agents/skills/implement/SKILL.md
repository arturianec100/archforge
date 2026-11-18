---
name: implement
description: Implement one roadmap task. Argument: task ID, e.g. S1-T03.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Do task $ARGUMENTS. Task ID format is <stage>-T<NN>.

Rules:
1. Read the pack /tmp/agent/pack-implement-<task ID>.md with ONE Read call. It holds
   conventions, the report format, the "Read" files, the current "Touch" files and the task.
   Do not search the repository and do not open other files. If the pack is missing, stop
   and tell the human to run ./scripts/agent-pack.mjs implement <task ID>.
2. Change only files in the task's "Touch" field.
3. Stop and report, change nothing more, if: an Assumption is false, a listed file is missing,
   the task is ambiguous, or the work needs a file outside "Touch".
4. Do not make design decisions. If the task needs one, stop and report the options.

Check every Assumption first. Make the acceptance criteria true. Do not build or run tests: the human does.
Report as the Task report in docs/reports.md.
