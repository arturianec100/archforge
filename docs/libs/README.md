# Libraries read on every relevant task

Max 1 line per library. Read by agents (AGENTS.md, before any C++ task) and chats.
Added or removed only by the human, after the architecture chat or an agent proposes it.
Each library in the first table has docs/libs/<name>.md. Libraries in the other tables may have one.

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
| tinycbor | chosen in chat (Q-005), verify |
| yyjson | chosen in chat (Q-004), verify |
| utf8proc | chosen in chat (vfs: normalization and character classes), verify licence and size |

## Cook-only tools (desktop, never in a game build)

These are used by cooker and the editor only (ADR-015, ADR-035). They do not count toward the web budget.

| Library | Why it is listed |
|---|---|
| dxc | HLSL to SPIR-V, ADR-015; candidate, verify version |
| spirv_cross | SPIR-V to GLSL 330 core and GLSL ES 300, ADR-015; candidate, verify version |
| jinja2cpp | template engine of shader_gen, decided 2026-12-25 (Q-017 closed) |
| stb_dxt | BC3 encoder for web-desktop and cook, approved by human (2026-12-27); verify version and licence |
| astcenc | ASTC encoder for web cook, approved by human (2026-12-27); licence Apache-2.0 (verify) |
| etcpak | ETC2 encoder for web cook, approved by human (2026-12-27); licence BSD (verify) |
| BC7 encoder | bc7enc or ISPC texcomp, approved by human (2026-12-27); the choice is open (Q-037) |
| meshoptimizer | vertex order and cache optimisation in cooker only; no codec in the runtime (resource_formats); candidate, verify |

