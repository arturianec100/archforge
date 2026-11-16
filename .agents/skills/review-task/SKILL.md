---
name: review-task
description: Read-only check of the current diff against one task. Argument: task ID.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Review task $ARGUMENTS. Task ID format is <stage>-T<NN>.
Change no files.

Read the pack /tmp/agent/pack-review-task-<task ID>.md with ONE Read call. It holds conventions,
the report format, the "Read" files, the task and the current diff (git diff HEAD). Do not search
the repository. If the pack is missing, stop and tell the human to run
./scripts/agent-pack.mjs review-task <task ID>.
Check: every acceptance criterion; changed files are inside "Touch"; docs/conventions.md;
the module's "Behavior rules"; no thread creation; no new dependencies;
tests exist for the "Tests" field.
Report as the Review report in docs/reports.md.
