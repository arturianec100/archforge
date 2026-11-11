---
name: implement
description: Implement one roadmap task. Argument: task ID, e.g. S1-T03.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Do task $ARGUMENTS. Task ID format is <stage>-T<NN>; the task is in docs/roadmap/<stage>.md.

Rules:
1. Read only the files in the task's "Read" field. Do not search the repository for more context.
2. Change only files in the task's "Touch" field.
3. Stop and report, change nothing more, if: an Assumption is false, a listed file is missing,
   the task is ambiguous, or the work needs a file outside "Touch".
4. Do not make design decisions. If the task needs one, stop and report the options.

Check every Assumption first. Make the acceptance criteria true. Build and run tests.
Report as the Task report in docs/reports.md.
