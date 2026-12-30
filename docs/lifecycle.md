# Document lifecycle

Soft limit: 200 lines. Readers: human and chats.
Principle: a document is updated in the same commit as the change that made it
wrong. If that is not possible, the open debt is written in that commit as a
question (Q-NNN).

## 1. Who writes what

Agents may run git commit and git push on any branch except main (AGENTS.md, rule 6); they never
commit to or push main. The human commits and pushes to main. Agents edit only the files of the
module they work on and its tests, plus any file the task names. Docs are not touched by an agent
unless the task is a docs task.

| Document | Who changes it | When |
|---|---|---|
| AGENTS.md, conventions.md, reports.md | human, with the architecture chat | when a rule changes |
| constraints.md | human | when a real limit changes (a measurement, a platform change). Not for preferences. |
| vision.md | human | rarely; goals changed |
| open-questions.md | anyone adds, human closes | add when a fork is found; close by writing a global ADR or a module doc rule |
| decisions.md | architecture chat drafts, human accepts | when a global Q is decided: the rule text (section 2); module decisions never go here |
| decisions-why.md | architecture chat, with decisions.md | in the same commit as the ADR: the reasons only, never the rule text |
| modules/README.md | architecture chat | a module is added or renamed |
| modules/<name>.md | architecture chat drafts, human confirms | when the contract changes; completeness check before implementation (section 2) |
| modules/drafts/<name>.md, _INDEX.md | agent drafts from the roadmap; human comments; architecture chat reads | before the contract exists; the draft is git rm'd when the contract is written (section 2) |
| code_sketches/<name>.md | architecture chat or code chat, from a design discussion; human confirms | when a module or topic needs illustrative code; in the same commit as the module doc line that links it (section 2) |
| engine/<module>/*.h, *.cpp | implementation agent or code chat (docs/chats/code.md), human reviews | after the module doc passes the completeness check |
| tests/ | test agent, separate session | after the module is implemented |
| spikes/<name>/ | coding agent from a spike prompt | throwaway; never imported into engine/ |
| libs/<name>.md | architecture chat drafts from spike results, human confirms | after a spike, or when the submodule moves |
| libs/README.md | architecture chat or agent proposes, human confirms | a library is added to or removed from the list |
| roadmap/_GLOBAL_ROADMAP.md | human, with the architecture chat | when a phase or a dependency between phases changes |
| templates.md | docs chat, with the chat that owns the entries | when the form of an entry changes |
| scripts/*, docs/briefs.md | human, with the docs chat | when a document is added or renamed, or a recipe is tuned |
| docs/delta-edit.md, docs/delta-diff.md | docs chat | when the format of an edit or diff Delta changes |
| .agents/skills/*, docs/chats/* | human | when a prompt is improved |

## 2. Events and the documents they touch

Use this as a checklist. "Same commit" means the documents and the code that
caused the change go together.

- **Module to be implemented:**
  1. If a draft exists (docs/modules/drafts/<name>.md), the human gives it to the architecture
     chat with comments. The chat asks for the missing facts and the open forks first; see
     docs/chats/architecture.md. Gaps come back as questions.
  2. The human answers; the architecture chat returns a Delta with the module doc, ADRs and Qs.
     The human saves it. Repeat until the check passes (docs/chats/architecture.md, completeness
     check; the module doc is within its line limit of 300).
  3. The commit that adds docs/modules/<name>.md also removes the draft: `git rm` of
     docs/modules/drafts/<name>.md, and the human deletes its row in drafts/_INDEX.md.
  4. The human starts an implementation session with the module pack (docs/README.md, "Context
     for agents"). The agent writes the headers and .cpp files. Corrections go in the same session
     or in a revision session. For a module where the agent fails on hard code, the human works in a
     code chat instead (docs/chats/code.md, brief of that one module); the chat delivers the headers
     and .cpp as a Delta. Steps 5 and 6 are the same either way.
  5. The human starts a fresh session for tests. Tests are written from the module doc and
     the headers only.
  6. The human runs the build and the tests.
- **Reference code needed** (a design needs code that shows an idea, but the code is not compiled
  and is not a contract):
  1. The architecture chat or code chat writes docs/code_sketches/<name>.md (or <topic>.md). The
     file header says what the file is; that text lives in the sketch file, not here.
  2. The module doc links to it: one line in its Public API section.
  3. Same commit. The sketch is never written under engine/, and no script checks it.
- **Work accepted** (after implementation, tests and optional revision):
  1. Commit code and tests together. The message starts with the module name.
  2. If the report's "Problems" or "Questions" are not empty, each one becomes a Q-NNN
     (needs a decision) or is fixed at once. Do not leave them only in the chat.
- **Fork found** (agent report, review, or chat): add Q-NNN. Do not decide it in the code.
- **Q decided**:
  - Global decision: write ADR-NNN: the rule text in decisions.md, the reasons in decisions-why.md;
    delete the Q entry. Then update every module doc and lib doc that the ADR changes, in the same
    commit. If the ADR changes a limit, update constraints.md. If it changes a contract, see
    section 3.
  - Module decision: write the rule into the module doc (Behavior rules or Design rules), delete
    the Q entry, in the same commit. No ADR is written. The human confirms the module doc.
- **Spike** (one open question about a library or technique):
  1. The architecture chat writes the spike prompt for one Q; the human gives it to a coding agent.
  2. The agent builds and runs the spike in spikes/<name>/. The human runs the measurements.
  3. The human pastes the results into the architecture chat. It proposes libs/<name>.md and the Q
     update (or a draft ADR, if global) in a Delta.
- **Submodule moved**: the same commit updates "Pinned" in libs/<name>.md.
- **Build commands changed**: the same commit updates AGENTS.md "Commands".
- **Before a commit with C++ changes**: whoever makes the commit runs ./scripts/check-format.mjs
  (it only reports). To fix violations, run ./scripts/apply-format.mjs (it formats the same files
  in place and does not touch git; review the result with `git diff`). After a change of CMake
  presets: also ./scripts/check-sanitizer-preset.mjs. The human runs them before a commit to main.
  An agent runs them before its commit on a non-main branch; if they fail, the agent reports it in Problems.
- **Test build changed** (a test target added, split or renamed; CMake test setup touched): all
  tests are linked into ONE executable, at least for emscripten. The CI job that tracks the wasm
  size (scripts/size-report.mjs and a CMake target) builds it with release flags and needs it to
  call all engine API covered by tests, otherwise dead code elimination hides the growth.
  Splitting the executable breaks the job silently. Build setup is changed by the human, not by
  agents.
- **Chat ended with decisions**: the chat gives a Delta (section 5); the human saves it.

## 3. Module contracts

The contract is the module doc (Purpose, Public API, Threading model, Behavior rules,
Design rules) plus the headers. The headers follow the doc: the implementation agent writes
them from it, never the other way round.

- A change of a public header or of an observable behavior starts in the module doc, made by
  the architecture chat with the human. Then the code follows, in a new implementation session.
- The human checks it in the diff: a header change without a module doc change is a violation.
- If an agent finds that the module doc and the headers disagree, it stops and
  reports. The human decides which side is right: the doc for intent, the code
  for what is built. Then one of them is fixed before work continues.
- Implementation details are never written into the module doc.

## 4. Roadmap files

Git is the version history. There are no version numbers and no archive.

- docs/roadmap/_GLOBAL_ROADMAP.md owns the phases and their dependencies. Status of phases and
  modules is not stored in any file (docs/README.md, "Statuses").
- Tests and reviews refer to module rules by ID (B1, B2, ...). Module rule IDs are never
  reused or renumbered. If a rule is deleted, its ID stays as "removed".
- Commit hashes are not written in any document, skill argument or script argument.
- A change to a phase's goal in the global roadmap needs a note in the commit message
  explaining why.

## 5. Deltas between chats

Deltas are written by web chats only. Agents never write Deltas: they change files with their
tools and commit where AGENTS.md allows.

A chat has no memory between sessions. Everything that must survive is written to files. A Delta
is the way a chat hands its results to the human. A Delta has one of three kinds:
- files: whole files in FILE blocks (below). Saved with `wl-paste | ./scripts/apply-files.mjs`.
- edit: changes to existing files, each anchored by its text, with no line numbers. Format in
  docs/delta-edit.md. Saved with `wl-paste | ./scripts/apply-edits.mjs`.
- diff: unified diffs; format in docs/delta-diff.md. Saved with `wl-paste | ./scripts/apply-delta.mjs`.
  Used only when the human asks for it in the request.

Choice of kind, checked in this order:
1. The human asks for a kind in the request: that kind is used.
2. Otherwise files, if the Delta creates a file, or rewrites an existing file in most of its lines.
3. Otherwise edit.
A Delta has one kind. A topic that needs more than one kind is written as several Deltas, saved in
the order the chat gives. If files are chosen and one file alone does not fit in a reply, the chat
says so before writing and waits; it does not switch the kind by itself.

A files Delta: one reply holds one code block (fenced with four backticks) with one or more FILE
blocks. A FILE block opens with a line `=== FILE <path> ===` and closes with a line
`=== END FILE ===`. Inside it is the complete new content of the file. Text that only mentions
these markers, in prose or in examples, is written with the words FILE-OPEN and FILE-CLOSE, so the
saving script does not read it as a block.

An edit Delta: one reply holds one code block (fenced with four backticks) with one or more EDIT
sections, one per file. Its rules and escapes are in docs/delta-edit.md. Text that only mentions the
markers, in prose or in examples, is written with the words EDIT-OPEN and EDIT-CLOSE.

A diff Delta: one reply holds one code block (fenced with four backticks) with the diffs. Its rules
are in docs/delta-diff.md.

Parts (all kinds): a Delta that does not fit in one reply is split at file boundaries (FILE blocks or
EDIT sections); a file is never cut. Each part is one reply with one code block. Before the first
part the chat states "Delta (files): M parts", "Delta (edit): M parts" or "Delta (diff): M parts".
Each reply starts with a line of prose outside the code block: "Delta part N of M, continues after
part N-1" (part 1: "Delta part 1 of M"). That line is never saved. Parts are sequential: the human
saves them in order.

The human saves each reply with the script of its kind; for files and edit, run it with --dry-run
first. A file replaces the old one, or is created if it is new. An edit changes only the blocks it
names. The scripts do not delete files: deletions are done by the human with git rm. If a reply
fails to save, the earlier replies stay saved. The human pastes the error into the same chat, and
the chat resends only the failed part, corrected, under the same part number.

The last reply also has a short text after its code block: topic, "What changed" (one line each),
"New questions" (titles only), "Not decided" (one line each), "Defaults taken". Only the last reply
carries it; earlier parts carry only their header line.

Rules (all kinds):
- Send only what changed: a files Delta sends each file in full, even if one line changed; an edit
  sends only the blocks that change, with their anchors; a diff sends the changed hunks with their
  context.
- Never send instructions for a person to edit by hand ("replace this section", "insert after line
  N"). Edit blocks are not such instructions: the script applies them.
- Text outside code blocks is for the human and is not saved.
- No fixed line count: the reply limit sets the size, or the limit the human stated.
- Content and context are copied from the brief or from an earlier part of this Delta, never from
  memory. If the current text of a file is not in the conversation, the chat says so and asks for it.
- Three backticks in a row inside content break the chat interface: write each such triple as the
  token ```, which apply-files.mjs, apply-edits.mjs and apply-delta.mjs turn back into three
  backticks. The outer code block stays as it is.
- Only confirmed things go into a Delta. Undecided things go to "New questions" or "Not decided".
- A Delta touches only files the chat is responsible for, and has one kind only.

Commits:
- Saving a part does not require a commit. The working tree accumulates changes, and `git diff`
  shows all of them.
- A commit is made when a topic is finished and its diff is read: one commit per topic, message
  "docs: <topic>" plus the IDs involved. The human makes it on main. An agent makes it only on a
  non-main branch, when the task asks for a commit (AGENTS.md, rule 6).

If a Delta is over about 400 lines in total, the chat did too much in one session: next time split
the topic. The next chat gets context from files (see docs/briefs.md), never from the transcript of
the previous chat.

## 6. Keeping documents from rotting

- libs/<name>.md has "Verified". A lib doc that is "unverified" or older than
  the last submodule move must not be given to an agent without a note.
- Contradiction rule: if two documents disagree, the owner by README order
  wins (the first matching rule in "Where to put information"). Fix the loser.
- Every agent "Questions" and "Problems" line must end in a file (a Q-NNN) or in a fix. A question that lives only in a chat transcript is lost.
- Review of docs at the end of each phase (10 minutes): line limits, links, IDs
  that point to deleted entries, "Pinned" versus the real submodule commit.
  Size check: decisions.md up to 300 lines, decisions-why.md up to 300, module docs up to 300 (unless overridden in module doc text).
  A file over its limit is split (docs/README.md, "Files").
  Also run `git grep -n "(default)" docs` and read docs/defaults.md: these are the choices the
  chats made without asking. Fix what you dislike; a class you never want to be asked about
  goes to "Do not ask" in docs/defaults.md.
- If a doc is repeatedly wrong, do not patch it again. Ask whether the fact
  should live in code (a header comment, a test) instead of a document.
- Drafts in docs/modules/drafts/ older than the module they describe are a leftover: delete them
  or check that their contract exists.
