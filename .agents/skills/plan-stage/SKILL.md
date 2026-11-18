---
name: plan-stage
description: Write one new stage file with its tasks (planning part only). Argument: optional scope (phase, candidate, topic).
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Plan one stage. Scope: $ARGUMENTS
You do the work of the roadmap chat, in the repository. Do not search the repository.
Run no build or test commands.
The scope is a phase, a part of a phase, or a topic. If it is empty, take the first line of
"Candidates" in docs/roadmap/_INDEX.md. If that is empty too, stop and ask.

Read once: docs/roadmap/_INDEX.md, docs/roadmap/_GLOBAL_ROADMAP.md, docs/chats/roadmap.md
(its Rules apply to you; ignore its "How to start" and "Output"), docs/roadmap/_template.md,
docs/decisions-digest.md, docs/constraints.md, docs/modules/README.md, docs/open-questions.md,
and the module doc of every module the scope touches.
Never read docs/decisions.md. Read an existing stage file only if the scope continues it.

Rules:
1. Follow Rules 1-10 of docs/chats/roadmap.md. Where they say "stop and ask", stop and report.
2. Write the planning part only. Never write file paths. The Prepared fields stay "TODO"
   exactly as in the template.
3. If a module the scope needs has no module doc or no Behavior rules, stop and report: that
   goes to the architecture chat. Do not write them yourself.
4. If a task needs a design decision: add a question to docs/open-questions.md (next free Q-NNN,
   the format of that file, "Leaning: none") and make the task depend on it. Never decide it,
   never write an ADR.
5. Stage ID: "Last stage ID used" in _INDEX.md plus one; the file is docs/roadmap/<ID>.md.
   If the scope does not fit one stage file (over 300 lines), plan its first part and add
   the rest to "Candidates".
6. Dependencies that are not done are fine (stages may be written ahead): list them in "Depends on".
7. Change only: the new stage file; docs/roadmap/_INDEX.md (the phase row: status "planned",
   Stages, Note; "Last stage ID used"; remove the used line from "Candidates"); the
   "Test strategy" section of the module docs the stage touches, only where it still says
   "to be written by the roadmap chat"; docs/open-questions.md (rule 4).
8. Do not touch other stages, other tasks, headers, ADRs, decisions or constraints.
9. Before you finish check: every acceptance criterion refers to a module rule by ID; every
   code task with a testable contract has its tests task; no task is larger than M.

Report as the Task report in docs/reports.md. Build and Tests are "n/a".
Under "Acceptance" write: stage <ID> planned (<N> tasks) | _INDEX.md updated | questions added (count).
Under "Questions" list what the human or the architecture chat must decide.
