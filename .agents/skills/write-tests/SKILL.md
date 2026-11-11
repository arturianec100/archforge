---
name: write-tests
description: Write tests from the specification for one task. Argument: task ID of a tests task.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Do tests task $ARGUMENTS. Task ID format is <stage>-T<NN>; the task is in docs/roadmap/<stage>.md.

Rules:
1. Read only the files in the task's "Read" field. Do not search the repository for more context.
2. Change only files in the task's "Touch" field.
3. Stop and report, change nothing more, if: an Assumption is false, a listed file is missing,
   the task is ambiguous, or the work needs a file outside "Touch".
4. Derive tests only from the acceptance criteria, the "Tests" field, and the module's
   "Behavior rules" and "Test strategy". Do not read .cpp files unless listed in "Read".
5. If a test fails, do not fix the implementation. Report the failing test and the criterion it checks.

Build and run tests. Report as the Task report in docs/reports.md.
