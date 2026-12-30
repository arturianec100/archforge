# Documentation map

One rule: every fact lives in exactly one file. Other files link to it by ID
(ADR-012, Q-007, modules/eventloop.md) and never copy its text.
The Consumer summary section of a module doc is the one allowed repetition: it is a summary
written from the module's own rules, and the pack script reads it (see "Context for agents").

History is kept by git. We do not keep archive folders. Outdated content is
deleted (see "Statuses").

## Files

Agent-facing files: HARD size limits. Agents read them, tokens are scarce.
Chat/human-facing files: SOFT limits. Split when the file becomes hard to scan.
Token cost of one line of markdown: about 30 (see "Context for agents").

| File | Limit | Reader | Content |
|---|---|---|---|
| AGENTS.md | 150 lines, hard | agent, always | general code rules, what to read before code, build/test commands, links |
| docs/lifecycle.md | 200 lines, soft | human, chats | who updates which document and when; roadmap files; Delta format |
| docs/reports.md | 150 lines, hard | agent, via skills | formats of agent reports |
| docs/conventions.md | 150 lines, hard | agent, via AGENTS.md | C++ style, file layout (.h/.cpp), naming, error handling |
| docs/constraints.md | 150 lines, hard | agent as needed, chats | limits we do not choose: budgets, platforms, compilers, bans |
| docs/modules/README.md | 1 line per module, hard | agent, chats | module list: name, purpose, dependencies |
| docs/modules/<name>.md | 300 lines, hard; renderer.md 400 (exception, 2026-12-24) | agent of that module | contract of one module (see template); includes a Consumer summary section |
| docs/modules/drafts/<name>.md | soft | architecture chat, human | pre-contract draft of a module, derived from the global roadmap; deleted by the commit that adds docs/modules/<name>.md (git keeps it) |
| docs/modules/drafts/_INDEX.md, _template.md | soft | architecture chat | list of drafts; form of a draft |
| docs/libs/<name>.md | 150 lines, hard | agent that uses it | how we use one third-party library; only if several modules use it directly, otherwise it is described in the module doc |
| docs/libs/README.md | 1 line per lib, soft | agent, chats | libraries read for every relevant task (the list) |
| docs/roadmap/_GLOBAL_ROADMAP.md | soft | human, chats | phases of the whole path to Game 1 and their dependencies (no status) |
| .agents/skills/<name>/SKILL.md | 150 lines, hard | human runs it, agent executes | reusable prompt (see "Skills") |
| docs/code_sketches/<name>.md | 300 lines, soft | coding agent of that module (in its pack, see "Context for agents"), human | reference code that illustrates a module or a topic (name of a module, or of a topic that no single module owns); not compiled, not contract; the header of the file is required |
| docs/vision.md | soft | human, chats | why we build this, games, long-term goals |
| docs/decisions.md | 300 lines, hard | agent (in every pack), human, chats | rules of global decisions: index table and the rule text of each ADR |
| docs/decisions-why.md | 300 lines, soft | human, chats; not in packs | reasons, rejected options, revisit conditions and supersede reasons of each ADR; never the rule text |
| docs/open-questions.md | 8 lines per Q, soft total | human, chats | undecided questions, "candidate" choices |
| docs/defaults.md | soft | chats | topics chats must not ask about; question classes the human answered "skip" |
| docs/templates.md | soft | chats | form of entries that live inside shared files (ADR, Q, list rows) |
| docs/terms.md | soft | chats, human; in every chat brief | definitions of project words (scene, prefab, override) |
| docs/chats/<name>.md | soft | human pastes it into a chat | prompt for one chat type (architecture, docs, code) |
| docs/delta-edit.md | soft | chats and human, when a Delta is an edit | rules of edit Deltas (OLD/NEW, AFTER, BEFORE) |
| docs/delta-diff.md | soft | chats and human, when a Delta is a diff | rules of diff Deltas (unified diff) |

If an agent-facing file exceeds its limit, split it. Do not shorten it by
deleting facts.

## Where to put information

Go from top to bottom. Stop at the first "yes".

1. Every coding task needs it (build command, code rule)?       -> AGENTS.md or conventions.md
2. It is the format of an agent's report?                       -> reports.md
3. It is a rule about who updates which document and when?      -> lifecycle.md
4. It is the status of a module or a phase, or which module is next? -> not stored in a file (see "Statuses")
5. It is an external limit we cannot choose (budget, platform)? -> constraints.md
6. It is a GLOBAL choice between options, and the choice is made (a coding task can break it)? -> decisions.md (the rule) and decisions-why.md (the reasons)
7. The choice is not made, or the option is a "candidate"?      -> open-questions.md
8. It describes the contract or behavior of one module, including a choice that only that module makes? -> modules/<name>.md
8a. It is reference code that illustrates a design, and it is not compiled and not normative? -> docs/code_sketches/<module>.md, or docs/code_sketches/<topic>.md if no single module owns the topic. The rule that the code illustrates still lives where rules 6 or 8 put it; the sketch only shows it.
9. It describes how to use a third-party library?               -> libs/<name>.md
10. It explains why or for whom?                                -> vision.md
11. It is a prompt for a chat (not an agent)?                   -> docs/chats/<name>.md
12. It is a prompt the human reuses?                            -> .agents/skills/<name>/SKILL.md
13. It is the form of an entry inside a shared file?            -> docs/templates.md
14. It is the meaning of a project word?                        -> docs/terms.md

Module decisions never go to decisions.md. Rule 8 takes them; if the reason matters, the module
doc keeps one line about it in its Requirements.

## If it fits two places

- The first matching rule above owns the full text.
- The other file keeps only a link, for example "see ADR-012".
- A global decision has two files: the rule text lives in decisions.md, the reasons live in
  decisions-why.md. Neither file repeats the other. Other files link to the ADR by ID.
- The module or lib doc owns the WHAT (the resulting contract or usage rule). Do not repeat the
  contract in ADRs and do not repeat the reasons in modules.
- A decision about one module or class is not copied anywhere: its rules live in
  docs/modules/<name>.md ("Design rules" or "Behavior rules"), and no ADR is written for it.
  A thin wrapper over a library has one doc, the module doc, not two.
- The Consumer summary of a module doc is the only summary allowed. It states no fact that the
  module's own rules do not state.
- Example: "no threads in single-threaded games" fits a decision and a
  constraint. The constraints rule comes first, so it lives in constraints.md and an ADR may link to it.
- If a file stays unclear without the copied text, it was cut badly. Re-cut it.

## Life of an idea

draft (docs/modules/drafts/<name>.md, pre-contract, not a decision)
  -> contract: the architecture chat writes docs/modules/<name>.md from the draft and the human's
     comments; the draft is deleted in the same commit. Ideas the human does not confirm become
     Q entries or are dropped.

question (Q-NNN in open-questions.md)
  -> decision: if global, ADR-NNN: the rule text in decisions.md, the reasons in decisions-why.md
     (the Q entry is deleted); if it concerns one module, its rules go straight into
     docs/modules/<name>.md and the Q entry is deleted
  -> affected modules/ and libs/ docs are updated in the same task.
  -> reference code: if the design needs code that shows an idea, docs/code_sketches/ (rule 8a);
     the module doc links to it.

## Statuses

- ADR: accepted | superseded by ADR-NNN | rejected.
  When superseded, delete the rule text in decisions.md (its index line stays) and the reasons in
  decisions-why.md (one line stays: the reason of the supersede). Git has the old text.
- decisions.md starts with an index table: ID | title | status | modules.
- Status of phases and modules is not stored in any file. A module is designed when
  docs/modules/<name>.md exists (ls docs/modules; the list is docs/modules/README.md).
  The state of the work is the git log. The next module is chosen in chat.

## Skills

A skill is a reusable prompt. The human types a slash command (for example
/implement common). The harness replaces the command with the skill body and
sends that body to the model as the human's request. The model never chooses
skills by itself, so a description is only a note for the human.

File: .agents/skills/<name>/SKILL.md

    ---
    name: <name>
    description: <one line for the human>
    disable-model-invocation: true
    metadata:
      opencode/autoinvoke: false
    ---
    <prompt body>

Rules:
- A skill that works with a module contains the rules of the work (what to read, what to
  touch, when to stop). The files come from the module pack, never from the human or the skill.
- Report formats come from docs/reports.md. A skill only names the format.
- Rules that hold for any request about code belong to AGENTS.md, not to skills.
- A skill contains no project knowledge. Knowledge lives in docs; the skill
  only points to it.
- Arguments (module name, free text) are passed by the human after the command
  and appear in the body as $ARGUMENTS.
- A skill does not have to be about code: it may be a docs task,
  a review, or a revision of the last result.

Existing skills: implement, write-tests, fix-build, revise. A skill is one way to start a
session; the human may also start a session with the same pack and a plain prompt.

## Context for agents

The unit of work is a module. A coding session (writing headers and .cpp files,
writing tests, or revising) reads ONE file, the module pack. The human builds it first with
./scripts/module-pack.mjs <mode> <module> (/tmp/agent/pack-<mode>-<module>.md). Modes:

- implement: headers (.h) and sources (.cpp) of the module, written from its doc;
- write-tests: headers only, no .cpp (tests are written from the doc and headers, never from sources);
- revise: the git diff of the last implementation, for requested corrections.

Reason: free endpoints bill every request as uncached, so fewer tool calls cost fewer tokens.
Each session runs in a fresh context: implementation, tests and revision are separate sessions.
The script is not written yet.

The pack holds, stable first (AGENTS.md is loaded by the harness, not in the pack):
1. docs/conventions.md
2. docs/decisions.md: the whole file (rules of global decisions only)
3. docs/modules/<module>.md: the whole file, for the module being worked on
4. docs/code_sketches/<module>.md, if it exists, and each topic sketch that the module doc links
   to: whole files, with their headers
5. the headers (.h) of the module; the .cpp only for implement and revise
6. for each dependency in the "depends on" column of docs/modules/README.md: ONLY the section
   "## Consumer summary" of that module's doc, and the headers (.h) of that module.
   Never the rest of the dependency's doc. For a lib: docs/libs/<name>.md
7. git diff HEAD, for revise

Rules:
- The module's files are found by the script: .h and .cpp recursively in engine/<module>/ or
  editor/<module>/. Docs do not list them.
- The script takes the Consumer summary by its exact heading "## Consumer summary", up to the
  next "## " heading. A module doc without that heading is a script error, not a silent empty section.
- Tests live in `tests/`, outside the module directories, so the pack script never includes them.
- Budget for the pack: target 30k tokens, hard cap 40k. Set by the human on 2026-12-23: the
  architecture chat's brief alone is over 30k with one module. Q-001 asks whether agents work
  well at these sizes.
- If a pack is over the target, the module or its sketch is too big. If it is over the cap, split
  the module. Do not raise the cap without a new decision.
- Estimates: 1 line of markdown ~ 30 tokens. Measured by the human on decisions.md (about 290 lines
  ~ 9k tokens, 2026-12-23); the earlier estimate of 12 tokens per line was wrong. Sizes of
  code sketches are not measured yet.
- Typical sizes: to be measured with the first packs.
- If the agent lacks context, it stops and names the missing path. It does not search.
- Free models often work worse on long contexts than the nominal size. When in doubt, cut.

## Scripts

Usage of each script is in the comment at its top. Documents only say when to run it.
Scripts for briefs and packs: docs/briefs.md. The human runs the scripts below before a commit
to main. An agent runs check-format.mjs and check-sanitizer-preset.mjs before its own commit on a
non-main branch (docs/lifecycle.md, section 2).

- scripts/apply-files.mjs: saves the FILE blocks of a Delta as whole files; --dry-run only lists them.
- scripts/apply-edits.mjs: saves the EDIT blocks of an edit Delta (format in docs/delta-edit.md);
  every block is checked in memory first; --dry-run checks and writes nothing.
- scripts/apply-format.mjs: formats C++ files in place with clang-format (the same files that
  check-format.mjs checks); changes nothing in git, review with git diff.
- scripts/apply-delta.mjs: applies a diff Delta (unified diff, docs/delta-diff.md); the human saves
  each part of it with `wl-paste | ./scripts/apply-delta.mjs`.
- scripts/check-format.mjs: checks C++ formatting, changes nothing.
- scripts/check-modules.mjs: checks docs/modules/README.md against the module docs and drafts;
  changes nothing.
- scripts/check-sanitizer-preset.mjs: checks that the asan/ubsan presets really enable the sanitizers.
- scripts/set-limit.mjs: sets the line limit of soft or hard files in the documents and lists the
  files over their limit; --dry-run first.
- scripts/size-report.mjs: raw and brotli size of wasm files. Used by the CI size job
  (docs/lifecycle.md, section 2, "Test build changed").
- scripts/module-pack.mjs: builds the pack (not written yet; see "Context for agents").

## Language

All documents are in English. Chats with the human may be in any language.
