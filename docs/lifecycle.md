# Document lifecycle

Soft limit: 150 lines. Readers: human and chats.
Principle: a document is updated in the same commit as the change that made it
wrong. If that is not possible, the open debt is written to STATE.md
("Known problems") in that commit.

## 1. Who writes what

The human is the only one who commits. Agents never run git commit or git push.
Agents edit only files listed in the task's "Touch" field. Docs are not
touched by an agent unless the task lists them.

| Document | Who changes it | When |
|---|---|---|
| AGENTS.md, conventions.md, reports.md | human, with the architecture chat | when a rule changes |
| constraints.md | human | when a real limit changes (a measurement, a platform change). Not for preferences. |
| vision.md | human | rarely; goals changed |
| open-questions.md | anyone adds, human closes | add when a fork is found; close by writing an ADR |
| decisions.md | architecture chat drafts, human accepts | when a Q is decided |
| modules/README.md | architecture chat | a module is added, renamed, or changes status |
| modules/<name>.md | architecture chat; an agent only if a task lists it in "Touch" | when the contract changes (see section 3) |
| libs/<name>.md | human or spike result | after a spike, or when the submodule moves |
| roadmap/<stage>.md, planning part of tasks | roadmap chat | see section 4 |
| roadmap/<stage>.md, "Prepared" fields | /prepare-stage (agent), human reads the diff | once per stage, when the stage becomes next (section 2) |
| STATE.md | /update-state (agent), or the human | after every accepted task (see section 2) |
| sh/*, docs/briefs.md | human | when a document is added or renamed, or a recipe is tuned |
| .agents/skills/*, docs/chats/* | human | when a prompt is improved |

## 2. Events and the documents they touch

Use this as a checklist. "Same commit" means the documents and the code that
caused the change go together.

- **Stage about to start**:
  1. Check that the stage's "Depends on" (other stages, ADRs, Qs) are done or closed.
  2. Run /prepare-stage <stage>. Read the diff: paths exist, "Touch" is minimal,
     the report's skipped tasks and questions are handled (a skipped task goes back to
     the roadmap chat or the architecture chat).
  3. Commit the stage file. Update "Active stage" in STATE.md.
- **Task stopped on a false Assumption or a missing file**: fix the cause (a missing
  header goes to the architecture chat), then run /prepare-stage <stage> <task ID>
  to redo that task.
- **Task accepted** (after /implement, optional /revise, /review-task):
  1. Commit code and tests. Message starts with the task ID.
  2. Mark the task done in the stage file (section 4).
  3. Run /update-state <task ID> <commit hash>, read the diff, commit.
  4. If the report's "Problems" or "Questions" are not empty, each one becomes
     a line in STATE.md "Known problems" or a Q-NNN. Do not leave them only in the chat.
- **Fork found** (agent report, review, or chat): add Q-NNN. Do not decide it in a task.
- **Q decided**: write ADR-NNN ("Closes: Q-NNN"), delete the Q entry, then update
  every document listed in the ADR's "Affects" in the same commit. If the ADR
  changes a limit, update constraints.md. If it changes a contract, see section 3.
- **Module contract changed**: see section 3.
- **Library spike finished**: update libs/<name>.md (Pinned, Verified, pitfalls).
  If the choice changed status, update its ADR or Q.
- **Submodule moved**: the same commit updates "Pinned" in libs/<name>.md.
- **Build commands changed**: the same commit updates AGENTS.md "Commands".
- **Stage finished**: section 4.
- **Chat ended with decisions**: the chat gives a Delta (section 5); the human applies it.

## 3. Module contracts

The contract is the module doc (Purpose, Behavior rules, Threading model) plus
the public headers. They must agree.

- A task that changes a public header or an observable behavior must list
  docs/modules/<name>.md in its "Touch" field. The roadmap author is responsible for this.
- /review-task checks that. A header change without a module doc change is a violation.
- If an agent finds that the module doc and the headers disagree, it stops and
  reports. The human decides which side is right: the doc for intent, the code
  for what is built. Then one of them is fixed before work continues.
- Implementation details are never written into the module doc.

## 4. Roadmap versioning

Git is the version history. There are no version numbers and no archive.

- Stage IDs are short and never reused (S1, S2, ...). Task IDs are
  <stage>-T<NN>, never reused, even if a task is deleted. Gaps are fine.
- Before a task is started, it can be edited in place.
- After a task is started or done, do not rewrite it. If the plan was wrong,
  mark it dropped and add a new task with a new ID that says "replaces <ID>".
- Each task has a status line: todo | done | dropped. When a task is done, shrink it to
  one line: ID, title, commit hash. The full text remains in git history.
  This keeps the stage file under its limit.
- A dropped task is shrunk the same way, with a one-line reason.
- When all tasks of a stage are done: check the stage's "Done when". If it holds,
  delete the stage file, add one line to STATE.md, and write any lasting lessons
  into the right document (constraints, libs, modules).
- Stage files may be written many stages ahead. Each has "Checked against: <commit>".
- Far stages may be coarse (title, goal, Done when, task titles). Fill "Read", "Touch",
  "Assumptions" when the stage becomes next.
- Stage files may be written many stages ahead. The planning part holds no file paths,
  so it does not depend on the repository state. Paths appear only in the "Prepared"
  fields, filled right before the stage starts.
- Acceptance criteria refer to module rules by ID (B1, B2, ...). Module rule IDs are never
  reused or renumbered. If a rule is deleted, its ID stays as "removed".
- A stage file may be up to 300 lines.
- A change to a stage's goal or "Done when" needs a note in the commit message explaining why.

## 5. Deltas between chats

A chat has no memory between sessions. Everything that must survive is written
to files. A Delta is the way a chat hands its results to the human.

A chat ends its work (or the human asks for it) with a Delta block:

    Delta for <chat topic>, YYYY-MM-DD
    1. File: <path>   Action: create | replace section | delete section | delete file
       Where: <section heading or ID>
       Text: <the new text, complete>
    2. ...
    New questions: <Q-NNN titles, or "none">
    Not decided: <one line each, or "none">

Rules:
- A Delta lists only what changed. It never repeats whole files, except new ones.
- Every item names an exact file and section. "Update the docs" is not an item.
- A Delta contains only things the human confirmed in the chat. Anything
  undecided goes to "New questions" or "Not decided".
- The human applies the Delta, reads the diff (git diff), then commits.
  Commit message: "docs: <topic>" plus the IDs involved.
- A Delta is max 40 lines. If it is longer, the chat did too much in one session.
- Next chat gets context from files (see the brief recipes), never from the
  previous chat's transcript.

## 6. Keeping documents from rotting

- STATE.md has an "Updated" date. If it is older than the last accepted task,
  it is stale: fix it before starting anything new.
- libs/<name>.md has "Verified". A lib doc that is "unverified" or older than
  the last submodule move must not be given to an agent without a note.
- Contradiction rule: if two documents disagree, the owner by README order
  wins (the first matching rule in "Where to put information"). Fix the loser.
- Every agent "Questions" and "Problems" line must end in a file (STATE.md or a Q).
  A question that lives only in a chat transcript is lost.
- Review of docs at the end of each stage (10 minutes): line limits, links, IDs
  that point to deleted entries, "Pinned" versus the real submodule commit.
  Checks that a script can do are listed in the dependency/checks document (doc 6 of the plan).
- If a doc is repeatedly wrong, do not patch it again. Ask whether the fact
  should live in code (a header comment, a test) instead of a document.
