---
name: review-task
description: Read-only check of the current diff against one task. Argument: task ID.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Review task $ARGUMENTS. Task ID format is <stage>-T<NN>; the task is in docs/roadmap/<stage>.md.
Change no files.

Read docs/conventions.md, the task, every file in its "Read" field, then the current diff (git diff).
Check: every acceptance criterion; changed files are inside "Touch"; docs/conventions.md;
the module's "Behavior rules"; no thread creation; no new dependencies;
tests exist for the "Tests" field.
Report as the Review report in docs/reports.md.
