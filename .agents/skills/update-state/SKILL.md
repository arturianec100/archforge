---
name: update-state
description: After an accepted task, update STATE.md and shrink the task in its stage file. Argument: task ID, commit hash, then the task report text.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Update the state after task: $ARGUMENTS
The first word is the task ID (<stage>-T<NN>), the second is the commit hash of the accepted
work, the rest is the task report. If the first word is not a task ID or the second is missing, stop and ask.

Read: STATE.md, the task in docs/roadmap/<stage>.md.

Rules:
1. Change only STATE.md and the task's entry in docs/roadmap/<stage>.md.
2. In the stage file, shrink the task to one line: ID, title, commit hash. Keep it in place.
   Do not touch other tasks.
3. In STATE.md, overwrite, do not append history:
   - "Updated": today's date.
   - "Done recently": add one line for this task at the top (ID, title, hash). Keep at most 7 lines.
   - "Next": remove this task; do not add or reorder anything else.
   - "Known problems": add one line for each item under "Problems" and "Questions" of the report,
     with its source task ID. Questions get the mark "needs Q?". Do not invent items.
4. Do not create Q-NNN, ADRs, or change decisions.md, open-questions.md, constraints.md or
   any module doc. Do not decide anything.
5. If the stage has no todo tasks left after this one, do not delete the stage file. Add the
   line "stage <ID> complete: check Done when" to "Next" and report it.
6. Stop and report, change nothing, if: STATE.md or the task is missing, the task is already
   shrunk, or the report text is missing.

Report as the Task report in docs/reports.md. Build and Tests are "n/a".
Under "Acceptance" list: stage file shrunk | STATE.md updated | problems added (count).
