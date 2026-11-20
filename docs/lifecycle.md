# Document lifecycle

Soft limit: 150 lines. Readers: human and chats.
Principle: a document is updated in the same commit as the change that made it
wrong. If that is not possible, the open debt is written in that commit as a
question (Q-NNN) or as a task in a stage file.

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
| decisions-digest.md | architecture chat, in the same Delta as the ADR | when an ADR is accepted or superseded (section 2) |
| modules/README.md | architecture chat | a module is added, renamed, or changes status |
| modules/<name>.md | architecture chat; an agent only if a task lists it in "Touch" | when the contract changes (see section 3) |
| libs/<name>.md | human or spike result | after a spike, or when the submodule moves |
| roadmap/<stage>.md, planning part of tasks | roadmap chat, or /plan-stage (agent), human reads the diff | see section 4 |
| roadmap/<stage>.md, "Prepared" fields | /prepare-stage (agent), human reads the diff | once per stage, when the stage becomes next (section 2) |
| roadmap/<stage>.md, a done task shrunk to one line | human | when the task is accepted (section 2) |
| roadmap/<stage>.md, deleting a finished stage | /close-stage (agent), human reads the diff | when the stage's "Done when" holds (section 4) |
| roadmap/_INDEX.md | human sets "Candidates"; /plan-stage or roadmap chat when planning; /close-stage when a stage finishes | see sections 2 and 4 |
| templates.md | docs chat, with the chat that owns the entries | when the form of an entry changes |
| scripts/*, docs/briefs.md | human, with the docs chat | when a document is added or renamed, or a recipe is tuned |
| .agents/skills/*, docs/chats/* | human | when a prompt is improved |

## 2. Events and the documents they touch

Use this as a checklist. "Same commit" means the documents and the code that
caused the change go together.

- **Next stage to detail**: the human sets the order in "Candidates" of docs/roadmap/_INDEX.md,
  or names the scope in the command. Run /plan-stage [scope] (or use the roadmap chat) and read
  the diff: no hidden decisions, new Qs are handled, a stopped run goes to the architecture chat.
  Commit. Then "Stage about to start" below.
- **Stage about to start**:
  1. Check that the stage's "Depends on" (other stages, ADRs, Qs) are done or closed.
  2. Run /prepare-stage <stage>. Read the diff: paths exist, "Touch" is minimal,
     the report's skipped tasks and questions are handled (a skipped task goes back to
     the roadmap chat or the architecture chat).
  3. Commit the stage file.
- **Task stopped on a false Assumption or a missing file**: fix the cause (a missing
  header goes to the architecture chat), then run /prepare-stage <stage> <task ID>
  to redo that task.
- **Task about to run** (/implement, /write-tests, /revise, /review-task): first run
  ./scripts/agent-pack.mjs <skill> <task ID>, then the slash command. The pack is a snapshot:
  rebuild it after any change of the files it holds.
- **Task accepted** (after /implement, optional /revise, /review-task):
  1. Shrink the task in the stage file to one line (section 4).
  2. Commit code, tests and the stage file together. The message starts with the task ID.
  3. If the report's "Problems" or "Questions" are not empty, each one becomes a Q-NNN
     (needs a decision), a task in the stage file (a defect to fix later: roadmap chat or
     /plan-stage) or is fixed at once. Do not leave them only in the chat.
- **Fork found** (agent report, review, or chat): add Q-NNN. Do not decide it in a task.
- **Q decided**: write ADR-NNN ("Closes: Q-NNN"), delete the Q entry, then update
  every document listed in the ADR's "Affects" in the same commit. If the ADR
  changes a limit, update constraints.md. If it changes a contract, see section 3.
  Also write its block in decisions-digest.md (replace the block of a superseded ADR).
- **Module contract changed**: see section 3.
- **Library spike finished**: update libs/<name>.md (Pinned, Verified, pitfalls).
  If the choice changed status, update its ADR or Q.
- **Submodule moved**: the same commit updates "Pinned" in libs/<name>.md.
- **Build commands changed**: the same commit updates AGENTS.md "Commands".
- **Before a commit with C++ changes**: the human runs ./scripts/check-format.mjs (it only
  reports; fix with clang-format -i). After a change of CMake presets: also
  ./scripts/check-sanitizer-preset.mjs. Agents do not run them.
- **Test build changed** (a test target added, split or renamed; CMake test setup touched): all
  tests are linked into ONE executable, at least for emscripten. The CI job that tracks the wasm
  size (scripts/size-report.mjs and a CMake target) builds it with release flags and needs it to
  call all engine API covered by tests, otherwise dead code elimination hides the growth.
  Splitting the executable breaks the job silently. Build setup is changed by the human, not by
  agents.
- **Stage finished**: all tasks closed. Run /close-stage <stage> [checked: all | ...] [lessons: ...]
  [phase done] and read the diff. "checked: all" means: you confirm that all tasks are fully done
  and "Done when" holds; the agent verifies nothing. Its Questions go to the human: the rest of the phase goes to
  "Candidates" in docs/roadmap/_INDEX.md, lessons for constraints, modules or ADRs go to the
  architecture chat. Commit. Details: section 4.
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
  one line: `## <ID>: <title> [done]`. The full text remains in git history; find the work by
  the task ID in commit messages (git log --grep). Commit hashes are not written in any
  document, skill argument or script argument.
  This keeps the stage file under its limit.
- A dropped task is shrunk the same way: `## <ID>: <title> [dropped: <reason>]`.
- When all tasks of a stage are done or dropped, /close-stage checks the stage's "Done when"
  (it runs nothing: it only needs the human's "checked:" text, or "checked: all"). If it is
  confirmed, it deletes the stage file, updates the phase row in docs/roadmap/_INDEX.md and writes
  lessons into docs/libs. If not, nothing changes: the missing work becomes new tasks.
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
Exception: the roadmap chat gives stage files complete, not as diffs (docs/chats/roadmap.md);
the human replaces the file by hand. Its other changes are a normal Delta.

A Delta has one or more parts. Each part is one message with ONE code block (fenced with four
backticks) holding a unified diff, which the human applies with `wl-paste | ./scripts/apply-delta.mjs`.
The last part also has a short text: topic, "New questions" (titles only), "Not decided"
(one line each).

Parts:
- Default size of a part: 150 changed lines. The human may tell the chat a smaller output limit
  at the start of the session; then the chat uses it.
- Parts are numbered "Delta part N of M" and are applied in order, on the working tree, with no
  commit between them. The context of part N+1 must take parts 1..N into account.
- Keep one file in one part. A new file larger than a part is split: the first part creates
  it, the next parts add lines after the last lines of the previous part.
- If a part fails to apply, the earlier parts stay applied. The human pastes the error into the
  same chat, and the chat resends only the failed part, corrected.

Diff rules for chats:
- Standard `git diff` format: `diff --git a/<path> b/<path>`, then `---` / `+++` lines, then
  hunks starting with `@@`. Paths are relative to the repository root.
- New file: `new file mode 100644`, `--- /dev/null`, `+++ b/<path>`, all lines start with `+`.
  Deleted file: `deleted file mode 100644`, `--- a/<path>`, `+++ /dev/null`, all lines start with `-`.
- Each hunk has at least 3 lines of context before and after, copied exactly from the file in
  the brief (or from an earlier part of this Delta). Never invent context. If the needed
  text is not available, say so and ask.
- Line numbers in `@@` may be approximate; the human's tool ignores the counts.
- Keep trailing double spaces of markdown lines as they are in the file.
- Changes of existing files are hunks, not full files. Full text only for new files.
- Only confirmed things go into the diff. Undecided things go to "New questions" or "Not decided".
- The diff touches only docs and headers that the chat is responsible for.

Commits:
- Applying a part does not require a commit. The working tree accumulates changes,
  and `git diff` shows all of them.
- The human commits when a topic is finished and its diff is read: one commit per topic,
  message "docs: <topic>" plus the IDs involved.

If a Delta is over about 400 changed lines in total, the chat did too much in one session:
next time split the topic. The next chat gets context from files (see docs/briefs.md),
never from the transcript of the previous chat.

## 6. Keeping documents from rotting

- libs/<name>.md has "Verified". A lib doc that is "unverified" or older than
  the last submodule move must not be given to an agent without a note.
- Contradiction rule: if two documents disagree, the owner by README order
  wins (the first matching rule in "Where to put information"). Fix the loser.
- Every agent "Questions" and "Problems" line must end in a file (a Q-NNN or a task in a
  stage file). A question that lives only in a chat transcript is lost.
- Review of docs at the end of each stage (10 minutes): line limits, links, IDs
  that point to deleted entries, "Pinned" versus the real submodule commit.
  Also run `git grep -n "(default)" docs` and read docs/defaults.md: these are the choices the
  chats made without asking. Fix what you dislike; a class you never want to be asked about
  goes to "Do not ask" in docs/defaults.md.
- If a doc is repeatedly wrong, do not patch it again. Ask whether the fact
  should live in code (a header comment, a test) instead of a document.
