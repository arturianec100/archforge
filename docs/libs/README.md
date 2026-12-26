# Libraries read on every relevant task

Max 1 line per library. Read by agents (AGENTS.md, before any C++ task) and chats.
Added or removed only by the human, after the architecture chat or an agent proposes it.
Each library in the first table has docs/libs/<name>.md. Libraries in the second table may have one.

## Read on every relevant task

| Library | Serves modules | Why it is listed |
|---|---|---|
| reflect | reflection, input (bind_actions) | field visits over aggregates; contract of reflection.md not written yet |
| diligent | renderer (planned) | rendering on web and desktop, ADR-014, fork rules |
| fixed_string | common, input, reflection | string literal as a template parameter; copied, namespace fixstr, subset in libs/fixed_string.md |
| rmlui | gui | RmlUI 6.3 layout and paint; adapter rules, no `.rml`, no backends of its own |
| zstd | bundles, cooker | compression of every ZIP entry in archives (method 93), all platforms; candidate, verify |
| minizip-ng | bundles, cooker | reading and writing every ZIP archive, all platforms; candidate, verify |

## Approved by the human

Rules for these libraries are in AGENTS.md. Each one is used only as those rules allow.

| Library | Why it is listed |
|---|---|
| sdl3 | approved by human |
| sdl_image | approved by human |
| sdl_mixer | approved by human |
| sdl_ttf | approved by human |
| spdlog | approved by human |
| doctest | approved by human |
| entt | approved by human |
| expected (tl::expected) | approved by human |
| jolt physics | approved by human |
| bvh | approved by human |

