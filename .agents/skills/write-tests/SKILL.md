---
name: write-tests
description: Write tests from the specification for one task. Argument: task ID of a tests task.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Do tests task $ARGUMENTS. Task ID format is <stage>-T<NN>.

Rules:
1. Read the pack /tmp/agent/pack-write-tests-<task ID>.md with ONE Read call. It holds
   conventions, the report format, the "Read" files, the current "Touch" files and the task.
   Do not search the repository and do not open other files. If the pack is missing, stop
   and tell the human to run ./scripts/agent-pack.mjs write-tests <task ID>.
2. Change only files in the task's "Touch" field.
3. Stop and report, change nothing more, if: an Assumption is false, a listed file is missing,
   the task is ambiguous, or the work needs a file outside "Touch".
4. Derive tests only from the acceptance criteria, the "Tests" field, and the module's
   "Behavior rules" and "Test strategy". Do not read .cpp files unless listed in "Read".
5. If a test fails, do not fix the implementation. Report the failing test and the criterion it checks.

Do not build or run tests: the human does. Report as the Task report in docs/reports.md.
