# Briefs for chats

A brief is what you paste as the first message of a new chat. Chats have no memory
between sessions; the brief rebuilds the context from files.

## Principles
- Never write a brief by hand. Run a script. The script prints the size.
- A brief = the chat's role prompt (docs/chats/<type>.md) + the files of its recipe.
- Recipes live in sh/recipes/<type>.txt, one path per line. They are the only place
  that says which files a chat type gets. Change them there.
- Order inside a brief: role prompt, stable documents, changing documents, task or diff last.
- A chat gets files, never the transcript of an older chat. What a chat decided
  reaches the next chat through a committed Delta (a unified diff, docs/lifecycle.md,
  section 5), applied with `wl-paste | sh/apply-delta.sh`.
- Budget: the script warns above 20k tokens (BRIEF_BUDGET overrides). Above the budget:
  pass fewer names, or split the work. Do not paste more.

## Chat types
| Type | Command | Arguments | Output of the chat |
|---|---|---|---|
| architecture | sh/brief.sh architecture [names] | modules or libs under discussion | Delta (ADRs, module docs, Qs) |
| roadmap | sh/brief.sh roadmap [names] | stage IDs, modules, libs involved | Delta (stage files) |
| spike | sh/brief.sh spike [names] | the lib or module under test | Delta (libs doc, Q update) + spike code |
| delegated task | sh/task-pack.sh <skill> <task-id> [text] | skill: implement, write-tests, review-task, revise | files + Task or Review report |

Usage: sh/brief.sh architecture vfs | wl-copy   (or xclip -selection clipboard)
Sizes per file and the total are printed to stderr.

## Typical sizes (estimates, tokens; replace with measured values after the first runs)
- architecture: 12-20k. Grows with decisions.md and with each named module (~1.5k).
- roadmap: 15-25k. Each stage file named adds up to ~1.8k.
- spike: ~10k.
- delegated task: 3-20k. Dominated by the task's "Read" files (budget 15k, see docs/README.md).
- Estimate = characters / 4. Code and non-English text cost more.
- When decisions.md exceeds ~8k tokens, add a script mode that prints the index table
  plus only the entries whose "Affects" mention the named modules.
  (The roadmap chat and the agents already read docs/decisions-digest.md instead of decisions.md.)

## Delegated tasks (strong browser chat instead of the agent)
For tasks the human chooses to delegate (responsible work).
1. Run sh/task-pack.sh implement S1-T03 | wl-copy and paste into the chat.
   The pack holds: AGENTS.md, conventions.md, reports.md, the task's "Read" files,
   the current content of its existing "Touch" files, the task, and the skill text
   with $ARGUMENTS filled in. For review-task and revise it also holds git diff HEAD.
   (New files must be added with git add -N first, or they are missing from the diff.)
2. The chat answers with complete files (<file path="...">) and a report.
   It cannot build or run tests; its Build and Tests lines say "not run".
3. You copy the files into the repository by hand.
4. Check: git status shows only files from "Touch". Read git diff. Build and run
   the tests yourself. If something fails, paste the output into the same chat and
   ask for corrected complete files.
5. Then the normal acceptance steps (docs/lifecycle.md, section 2). In STATE.md and
   the commit use your real Build/Tests results, not the chat's.
- Tests for a task go through a separate write-tests pack. Its pack has no .cpp
  files unless the task's "Read" lists them, so tests stay derived from the specification.
- After a chat's answer, the original pack is not reused. Rebuild it: files may have changed.
