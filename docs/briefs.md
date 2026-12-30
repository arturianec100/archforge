# Briefs for chats

A brief is what you paste as the first message of a new chat. Chats have no memory
between sessions; the brief rebuilds the context from files.

## Principles
- Never write a brief by hand. Run a script. The script prints the size.
- A brief = the chat's role prompt (docs/chats/<type>.md) + the files of its recipe.
- Recipes live in scripts/recipes/<type>.txt, one path per line. They are the only place
  that says which files a chat type gets. Change them there. Special lines:
  `@file-sizes` (line counts of all files, no content), a path ending with `/` (all files of
  that directory, recursively), a path with `@` (repeated per name from the command line),
  a leading `?` (silent if the file is missing), `@index <dir> ...` (names only: which .md files
  of these directories the brief does not contain; put it last in the recipe).
- A brief is a subset of the repository. Absence from a brief is never absence from the
  repository: a module listed in docs/modules/README.md exists even when its file is not in the
  brief. The `index` block shows such files as NOT in brief.
- Order inside a brief: role prompt, stable documents, changing documents, task or diff last.
- A chat gets files, never the transcript of an older chat. What a chat decided
  reaches the next chat through a committed Delta (files, edit or diff; docs/lifecycle.md,
  section 5), saved by the human with the script of its kind (apply-files.mjs, apply-edits.mjs or
  apply-delta.mjs).
- Budget: the script warns above 20k tokens (BRIEF_BUDGET overrides). Above the budget:
  pass fewer names, or split the work. Do not paste more.

## Chat types
| Type | Command | Arguments | Output of the chat |
|---|---|---|---|
| architecture | ./scripts/brief.mjs architecture [names] | modules or libs under discussion | Delta (module docs, ADRs, Qs, spike prompts) |
| docs | ./scripts/brief.mjs docs [paths] | extra files the change needs (a skill, a doc) | Delta (docs, prompts, skills, scripts) |
| code | ./scripts/brief.mjs code <module> | exactly one module name | Delta (headers and .cpp of that module; module doc only if the human confirms a change) |

The kind of each Delta (files, edit or diff) is chosen by docs/lifecycle.md, section 5.

Usage: ./scripts/brief.mjs architecture vfs | wl-copy   (or xclip -selection clipboard)
Sizes per file and the total are printed to stderr.
The docs brief holds process, templates, chat prompts and scripts, but no records (ADRs, Qs, module and lib docs, skills): attach what the task needs with `repomix --include`.
The code brief holds the module doc but not its headers: the human pastes the headers of the module
and of any module the chat asks about.

## Typical sizes (estimates, tokens; replace with measured values after the first runs)
- architecture: 12-20k. Grows with decisions.md and with each named module (~1.5k).
- Estimate = characters / 4. Code and non-English text cost more.
- When decisions.md exceeds ~8k tokens, add a script mode that prints the index table
  plus only the entries whose "Affects" mention the named modules.
