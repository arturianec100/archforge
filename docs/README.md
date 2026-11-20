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
| AGENTS.md | 50 lines, hard | agent, always | general code rules, build/test commands, links |
| docs/lifecycle.md | 150 lines, soft | human, chats | who updates which document and when; roadmap versioning; Delta format |
| docs/reports.md | 40 lines, hard | agent, via skills | formats of agent reports |
| docs/conventions.md | 110 lines, hard | agent, via AGENTS.md | C++ style, file layout (.h/.cpp), naming, error handling |
| docs/constraints.md | 120 lines, hard | agent as needed, chats | limits we do not choose: budgets, platforms, compilers, bans |
| docs/modules/README.md | 1 line per module, hard | agent, chats | module list: name, purpose, status, dependencies |
| docs/modules/<name>.md | 120 lines, hard | agent of that module | contract of one module (see template) |
| docs/libs/<name>.md | 80 lines, hard | agent that uses it | how we use one third-party library; only if several modules use it directly, otherwise it is described in the module doc |
| docs/roadmap/<stage>.md | 300 lines, hard | agent and human | tasks of one stage |
| docs/roadmap/_INDEX.md | 60 lines, soft | human, chats, /plan-stage | status of the global roadmap phases, last stage ID, candidates for detailing |
| docs/roadmap/_GLOBAL_ROADMAP.md | soft | human, chats, /plan-stage | phases of the whole path to Game 1 and their dependencies (no status) |
| .agents/skills/<name>/SKILL.md | 60 lines, hard | human runs it, agent executes | reusable prompt (see "Skills") |
| docs/vision.md | soft | human, chats | why we build this, games, long-term goals |
| docs/decisions.md | soft | human, architecture chat | ADR log: index table + entries |
| docs/decisions-digest.md | 100 lines, hard | agent via "Read", chats | accepted GLOBAL decisions as one-line rules ("use A, not B"); module-local ones live in the module doc |
| docs/open-questions.md | 8 lines per Q, soft total | human, chats | undecided questions, "candidate" choices |
| docs/defaults.md | soft | chats | topics chats must not ask about; question classes the human answered "skip" |
| docs/templates.md | soft | chats | form of entries that live inside shared files (ADR, Q, digest block, list rows) |
| docs/chats/<name>.md | soft | human pastes it into a chat | prompt for one chat type (architecture, roadmap, spike, docs) |

If an agent-facing file exceeds its limit, split it. Do not shorten it by
deleting facts.

## Where to put information

Go from top to bottom. Stop at the first "yes".

1. Every coding task needs it (build command, code rule)?       -> AGENTS.md or conventions.md
2. It is the format of an agent's report?                       -> reports.md
3. It is a rule about who updates which document and when?      -> lifecycle.md
4. It is which phase of the global roadmap is done or next to detail? -> docs/roadmap/_INDEX.md
5. It is an external limit we cannot choose (budget, platform)? -> constraints.md
6. It is a choice between options and the choice is made?       -> decisions.md
7. The choice is not made, or the option is a "candidate"?      -> open-questions.md
8. It describes the contract or behavior of one module?         -> modules/<name>.md
9. It describes how to use a third-party library?               -> libs/<name>.md
10. It is a piece of work with an acceptance criterion?          -> roadmap/<stage>.md
11. It explains why or for whom?                                 -> vision.md
12. It is a prompt for a chat (not an agent)?                   -> docs/chats/<name>.md
13. It is a prompt the human reuses?                            -> .agents/skills/<name>/SKILL.md
14. It is the form of an entry inside a shared file?             -> docs/templates.md

## If it fits two places

- The first matching rule above owns the full text.
- The other file keeps only a link, for example "see ADR-012".
- ADR owns the WHY (options, reasons). The module or lib doc owns the WHAT
  (the resulting contract or usage rule). Do not repeat the why in modules
  and do not repeat the contract in ADRs.
- One allowed copy: docs/decisions-digest.md keeps one-line rules of global ADRs, so that agents
  need not read decisions.md. It is a projection written in the same Delta as the ADR.
  If it differs from the ADR, the ADR wins; fix the digest.
- A decision about one module or class is not copied anywhere: its rules live in
  docs/modules/<name>.md ("Design rules" or "Behavior rules"), the ADR (if any) keeps the why.
  A thin wrapper over a library has one doc, the module doc, not two.
- Example: "no threads in single-threaded games" fits a decision and a
  constraint. Rule 3 comes first, so it lives in constraints.md and an ADR may link to it.
- If a file stays unclear without the copied text, it was cut badly. Re-cut it.

## Life of an idea

question (Q-NNN in open-questions.md)
  -> decision (ADR-NNN in decisions.md; the Q entry is deleted, ADR says "closes Q-NNN")
  -> affected modules/ and libs/ docs and the ADR's block in decisions-digest.md are updated in the same task.

## Statuses

- ADR: accepted | superseded by ADR-NNN | rejected.
  When superseded, delete the entry body. Keep only its index line and a
  one-line reason. Git has the old text.
- decisions.md starts with an index table: ID | title | status | modules.
- A finished roadmap stage file is deleted by /close-stage; its phase row in
  docs/roadmap/_INDEX.md gets a note. There is no file for "the current state":
  it is the git log, the open tasks in stage files and _INDEX.md.

## Skills

A skill is a reusable prompt. The human types a slash command (for example
/implement R1-T03). The harness replaces the command with the skill body and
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
- A skill that works with a roadmap task contains the task rules (what to read,
  what to touch, when to stop). The file lists themselves come from the task in
  docs/roadmap/ (fields Read, Touch), never from the human or the skill.
- Report formats come from docs/reports.md. A skill only names the format.
- Rules that hold for any request about code belong to AGENTS.md, not to skills.
- A skill contains no project knowledge. Knowledge lives in docs; the skill
  only points to it.
- Arguments (task ID, free text) are passed by the human after the command
  and appear in the body as $ARGUMENTS.
- A skill does not have to be about code or roadmap: it may be a docs task,
  a review, or a revision of the last result.

Existing skills: implement, write-tests, fix-build, review-task, revise, plan-stage, prepare-stage, close-stage.

## Context for agents

For skills that work with a roadmap task, the agent reads files itself. The human
does not paste files. What the agent reads is set by the task's "Read" field, filled
by /prepare-stage. For other requests the agent reads what the request names, plus AGENTS.md.
/prepare-stage is the only skill that may search the repository.

/implement, /write-tests, /revise and /review-task read ONE file, the pack. The human builds it first with
./scripts/agent-pack.mjs <skill> <task ID> (/tmp/agent/pack-<skill>-<task ID>.md). The pack is
made from the same "Read" and "Touch" fields, so the rules below still hold. Reason: free
endpoints bill every request as uncached, so fewer tool calls cost fewer tokens.

Order of context (stable first):
1. AGENTS.md (loaded by the harness)
2. docs/conventions.md (only if the task writes code)
3. the task text
4. the module doc(s) of the module(s) the task touches
5. the lib doc(s) of the libraries the task uses
6. headers (.h) named in "Read"

Rules:
- Prefer headers to .cpp. Put a .cpp in "Read" only if the task changes it.
- A task text is at most 40 lines.
- Agents never read docs/decisions.md (long, written for the architecture chat). Accepted decisions
  reach them through docs/decisions-digest.md, which /prepare-stage puts into "Read" of code and tests tasks.
- Budget for "Read" content: target 15k tokens, hard cap 25k. These numbers are
  guesses, to be calibrated (see Q-001).
- Estimates: 1 line of markdown ~ 12 tokens; a 200-line header ~ 2.5k tokens.
  Typical sizes: AGENTS.md 0.7k, conventions.md 1k, module doc 1.5k, lib doc 1k, task 0.6k.
- If a task needs more than the budget, the task is too big. Split it, do not
  raise the budget.
- If the agent says it lacks context, fix the "Read" field. Do not tell it to search.
- Free models often work worse on long contexts than the nominal size. When in doubt, cut.
- At review, the human checks: "Read" within budget, "Touch" is minimal.

## Scripts

Usage of each script is in the comment at its top. Documents only say when to run it.
Scripts for briefs and packs: docs/briefs.md. The human runs the scripts below; agents do not.

- scripts/check-format.mjs: checks C++ formatting, changes nothing.
- scripts/check-sanitizer-preset.mjs: checks that the asan/ubsan presets really enable the sanitizers.
- scripts/size-report.mjs: raw and brotli size of wasm files. Used by the CI size job
  (docs/lifecycle.md, section 2, "Test build changed").

## Language

All documents are in English. Chats with the human may be in any language.
