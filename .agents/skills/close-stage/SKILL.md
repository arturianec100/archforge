---
name: close-stage
description: Close a finished stage (check it, delete its file, update docs/roadmap/_INDEX.md). Argument: stage ID, then optional text from the human.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Close stage $ARGUMENTS. The first word is the stage ID (e.g. S1); the stage is in docs/roadmap/<stage>.md.
The rest is free text from the human, with optional parts:
"checked: ..." what the human verified by hand (a browser run, a measurement on the device);
"lessons: ..." lasting lessons, each naming the document it belongs to;
"phase done" if the stage finished its whole phase.
If the first word is not an existing stage ID, stop and ask. Do not search the repository.

Read: the stage file, docs/roadmap/_INDEX.md, docs/open-questions.md, AGENTS.md (Commands).
Read the phase in docs/roadmap/_GLOBAL_ROADMAP.md only if "Done when" of the stage is unclear.

Check first. Change nothing until all three checks pass:
1. No task of the stage has "Status: todo". A task is closed if its heading ends with
   [done] or [dropped: <reason>] and it has no body, or if it has Status done or dropped.
2. Split "Done when" into separate statements. Each one must be proven by something you ran
   (build, tests, a command) or be covered by the "checked:" text. An unproven statement stops the run.
3. Run build and tests with the commands from AGENTS.md. Both must pass. If a command there is
   "<fill>", stop.
If a check fails: change nothing, report status blocked, one line per failed check
(for 1 the todo task IDs, for 2 the unproven statements).

Then, in this order:
4. Delete docs/roadmap/<stage>.md.
5. In docs/roadmap/_INDEX.md change the phase row whose "Stages" column names this stage:
   - Note: add "<stage> done: <its Done when in one short line>". Keep older notes.
   - Status: "done" only if the human text says "phase done"; otherwise leave it as it is.
   - Do not change "Last stage ID used" or "Candidates".
   If no row names the stage, change nothing there and report it under Problems.
6. "lessons:" text: add each lesson that names a docs/libs/<name>.md as one line under
   "Known pitfalls" there (symptom -> cause -> fix). Respect the 80-line limit of that file.
   Do not edit constraints.md, decisions.md, decisions-digest.md, module docs or headers:
   list each lesson that belongs there under Questions, with the target document.
7. For every question in docs/open-questions.md whose "Blocks" names a task of this stage,
   list it under Questions (Q-NNN, the task ID). Do not edit the question.
8. If the stage covered only a part of its phase, say under Questions that the rest is not in
   "Candidates". Do not add it yourself.

Change only the files named above. Do not commit. Do not make decisions.

Report as the Task report in docs/reports.md. Build and Tests are the results of check 3.
Under "Acceptance" write: checks 1-3 pass | stage file deleted | _INDEX.md updated | lessons added (count).
