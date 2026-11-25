# Documentation map

One rule: every fact lives in exactly one file. Other files link to it by ID
(ADR-012, Q-007, modules/vfs.md) and never copy its text.

History is kept by git. We do not keep archive folders. Outdated content is
deleted (see "Statuses").

## Files

Agent-facing files: HARD size limits. Agents read them, tokens are scarce.
Chat/human-facing files: SOFT limits. Split when the file becomes hard to scan.

| File | Limit | Reader | Content |
|---|---|---|---|
| AGENTS.md | 80 lines, hard | agent, always | general code rules, what to read before code, build/test commands, links |
| docs/lifecycle.md | 150 lines, soft | human, chats | who updates which document and when; roadmap files; Delta format |
| docs/reports.md | 40 lines, hard | agent, via skills | formats of agent reports |
| docs/conventions.md | 110 lines, hard | agent, via AGENTS.md | C++ style, file layout (.h/.cpp), naming, error handling |
| docs/constraints.md | 120 lines, hard | agent as needed, chats | limits we do not choose: budgets, platforms, compilers, bans |
| docs/modules/README.md | 1 line per module, hard | agent, chats | module list: name, purpose, dependencies |
| docs/modules/<name>.md | 120 lines, hard | agent of that module | contract of one module (see template) |
| docs/libs/<name>.md | 80 lines, hard | agent that uses it | how we use one third-party library; only if several modules use it directly, otherwise it is described in the module doc |
| docs/libs/README.md | 1 line per lib, soft | agent, chats | libraries read for every relevant task (the list) |
| docs/roadmap/_INDEX.md | 60 lines, soft | human, chats | status of phases and modules, the next module |
| docs/roadmap/_GLOBAL_ROADMAP.md | soft | human, chats | phases of the whole path to Game 1 and their dependencies (no status) |
| .agents/skills/<name>/SKILL.md | 60 lines, hard | human runs it, agent executes | reusable prompt (see "Skills") |
| docs/vision.md | soft | human, chats | why we build this, games, long-term goals |
| docs/decisions.md | 150 lines, soft | agent, human, chats | ADR log: index table + short entries (max 15 lines each) |
| docs/open-questions.md | 8 lines per Q, soft total | human, chats | undecided questions, "candidate" choices |
| docs/defaults.md | soft | chats | topics chats must not ask about; question classes the human answered "skip" |
| docs/templates.md | soft | chats | form of entries that live inside shared files (ADR, Q, list rows) |
| docs/chats/<name>.md | soft | human pastes it into a chat | prompt for one chat type (architecture, spike, docs) |
| docs/delta-diff.md | soft | nobody now; kept for a possible return to diff Deltas | the old unified-diff rules |

If an agent-facing file exceeds its limit, split it. Do not shorten it by
deleting facts.

## Where to put information

Go from top to bottom. Stop at the first "yes".

1. Every coding task needs it (build command, code rule)?       -> AGENTS.md or conventions.md
2. It is the format of an agent's report?                       -> reports.md
3. It is a rule about who updates which document and when?      -> lifecycle.md
4. It is the status of a phase or a module, or which module is next? -> docs/roadmap/_INDEX.md
5. It is an external limit we cannot choose (budget, platform)? -> constraints.md
6. It is a choice between options and the choice is made?       -> decisions.md
7. The choice is not made, or the option is a "candidate"?      -> open-questions.md
8. It describes the contract or behavior of one module?         -> modules/<name>.md
9. It describes how to use a third-party library?               -> libs/<name>.md
10. It explains why or for whom?                                -> vision.md
11. It is a prompt for a chat (not an agent)?                   -> docs/chats/<name>.md
12. It is a prompt the human reuses?                            -> .agents/skills/<name>/SKILL.md
13. It is the form of an entry inside a shared file?            -> docs/templates.md

## If it fits two places

- The first matching rule above owns the full text.
- The other file keeps only a link, for example "see ADR-012".
- ADR owns the WHY (reasons, rejected options). The module or lib doc owns the WHAT
  (the resulting contract or usage rule). Do not repeat the why in modules
  and do not repeat the contract in ADRs.
- A decision about one module or class is not copied anywhere: its rules live in
  docs/modules/<name>.md ("Design rules" or "Behavior rules"), the ADR (if any) keeps the why.
  A thin wrapper over a library has one doc, the module doc, not two.
- Example: "no threads in single-threaded games" fits a decision and a
  constraint. The constraints rule comes first, so it lives in constraints.md and an ADR may link to it.
- If a file stays unclear without the copied text, it was cut badly. Re-cut it.

## Life of an idea

question (Q-NNN in open-questions.md)
  -> decision (ADR-NNN in decisions.md; the Q entry is deleted, ADR says "closes Q-NNN")
  -> affected modules/ and libs/ docs are updated in the same task.

## Statuses

- ADR: accepted | superseded by ADR-NNN | rejected.
  When superseded, delete the entry body. Keep only its index line and a
  one-line reason. Git has the old text.
- decisions.md starts with an index table: ID | title | status | modules.
- Status of phases and modules lives only in docs/roadmap/_INDEX.md. There is no file for
  "the current state": it is the git log and _INDEX.md.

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

Existing skills: implement, write-tests, fix-build, revise.

## Context for agents

The unit of work is a module. /implement, /write-tests and /revise read ONE file,
the module pack. The human builds it first with ./scripts/module-pack.mjs <mode> <module>
(/tmp/agent/pack-<skill>-<module>.md). Reason: free endpoints bill every request as uncached, so
fewer tool calls cost fewer tokens. Each mode runs in a fresh session. The script is not written yet.

The pack holds, stable first (AGENTS.md is loaded by the harness, not in the pack):
1. docs/conventions.md
2. docs/decisions.md: the entries of Scope global and the entries of the module
3. docs/modules/<module>.md
4. the headers (.h) of the module; the .cpp only for implement and revise
5. for each dependency in the "depends on" column of docs/modules/README.md: the module doc and
   headers of a module, or docs/libs/<name>.md of a lib
6. git diff HEAD, for revise

Rules:
- The module's files are found by the script: .h and .cpp recursively in engine/<module>/ or
  editor/<module>/. Docs do not list them.
- Tests are written from the module doc and the headers only; the write-tests pack has no .cpp.
- Tests live in `tests/`, outside the module directories, so the pack script never includes them (ADR-013).
- Budget for the pack: target 15k tokens, hard cap 25k. These numbers are
  guesses, to be calibrated (see Q-001).
- Estimates: 1 line of markdown ~ 12 tokens; a 200-line header ~ 2.5k tokens.
  Typical sizes: AGENTS.md 1.2k, conventions.md 1k, module doc 1.5k, lib doc 1k.
- If a pack is over the budget, the module is too big. Split the module, do not raise the budget.
- If the agent lacks context, it stops and names the missing path. It does not search.
- Free models often work worse on long contexts than the nominal size. When in doubt, cut.

## Scripts

Usage of each script is in the comment at its top. Documents only say when to run it.
Scripts for briefs and packs: docs/briefs.md. The human runs the scripts below; agents do not.

- scripts/apply-files.mjs: saves the FILE blocks of a Delta as whole files; --dry-run only lists them.
- scripts/apply-delta.mjs: applies an old unified-diff Delta (docs/delta-diff.md); not used now.
- scripts/check-format.mjs: checks C++ formatting, changes nothing.
- scripts/check-sanitizer-preset.mjs: checks that the asan/ubsan presets really enable the sanitizers.
- scripts/size-report.mjs: raw and brotli size of wasm files. Used by the CI size job
  (docs/lifecycle.md, section 2, "Test build changed").

## Language

All documents are in English. Chats with the human may be in any language.
