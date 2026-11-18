---
name: prepare-stage
description: Fill the Prepared fields (Read, Touch, Do not touch, Assumptions) of the todo tasks of one stage. Argument: stage ID, optionally followed by task IDs to redo those (overwrites filled fields).
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Prepare stage $ARGUMENTS. The first word is the stage ID (e.g. S1); the stage is in docs/roadmap/<stage>.md.
Words after it, if any, are task IDs: prepare only those tasks, and overwrite their Prepared
fields even if already filled. Without task IDs, prepare only tasks whose Prepared fields are "TODO".
This is the only skill that may search the repository (git ls-files, grep, headers).
Run no build or test commands.

Read once, for the whole stage: the stage file, docs/conventions.md, docs/decisions-digest.md,
docs/modules/README.md, the module doc of every module the tasks name, the lib doc of every
library they use, and the public headers (.h) you need. Prefer headers to .cpp. Read a .cpp
only if a task changes it.

Rules:
1. Change only the four fields under "Prepared" of tasks in this stage file: Read, Touch,
   Do not touch, Assumptions. Change nothing else, not even the planning part.
2. Prepare tasks with Status: todo only (those named by ID, or else those with "TODO" fields).
   Skip done and dropped tasks, even if named.
3. Replace the whole value of each field, including the explanation in parentheses.
   Keep the label format: bold label with a colon, two spaces at the end of the line.
4. Read and Touch: exact paths on ONE line, separated by commas, no spaces inside a path.
   Touch may name new files; their names follow docs/conventions.md and the layout of the
   module's existing files.
5. Every path in Read must either exist now, or be in the Touch of an earlier task of this
   stage that this task depends on (directly or through other tasks). In the second case
   add an Assumption: "<path> is created by <task ID>". Never list a path that satisfies neither.
6. Process tasks in dependency order and keep a list of what each task touches, so that two
   tasks do not Touch the same file unless one depends on the other. If they do, add an
   Assumption saying which task goes first.
7. Touch is minimal. Add docs/modules/<name>.md to Touch only if the task changes a public
   header or an observable behavior. Never add build files unless the task says so.
8. If the task is a tests task (its title or Goal says so): Read holds the module doc, the
   digest, the public headers and the fakes; no .cpp files. Touch holds only test files.
9. Budget per task: Read content 15k tokens, hard cap 25k (wc -c, chars / 4). For a file that
   an earlier task creates, estimate by the module doc; write "verify size" in Assumptions.
   The task text with Prepared is at most 40 lines.
10. Assumptions: each is one line the agent can check (a file exists, a function is declared,
    a library version). Put "verify" next to a fact you have not checked in the repository.
11. Do not make design decisions. Do not edit headers or docs to make a task fit.
12. A task that cannot be prepared stays "TODO" in all four fields, and you continue with the
    others. Reasons: it depends on a task of ANOTHER stage that is not done, or on an open
    Q or missing ADR; a module doc or a header its acceptance criteria rely on is missing and
    no earlier task of this stage creates it; an acceptance criterion refers to a Behavior
    rule that does not exist; Read does not fit the budget (the task must be split by the
    roadmap chat); you cannot tell where tests live and the conventions do not say.
    A task that depends on a task of this stage that is not done is NOT a reason to skip it.
    If the task was named by ID and had filled fields, keep the old values and report the reason.
13. Add docs/decisions-digest.md to Read of every task that writes code or tests; it counts toward
    the budget. Never add docs/decisions.md.

Report as the Task report in docs/reports.md. Build and Tests are "n/a".
Under "Acceptance" write one entry per task: <ID> prepared | skipped, with a one-line reason
for every skipped task. Under "Questions" list anything the human or the roadmap chat must
decide.
