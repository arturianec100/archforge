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
| zstd | bundles, cooker | compression of ZIP entries (method 93); KTX2 entries are stored, not compressed again (ADR-042); candidate, verify |
| minizip-ng | bundles, cooker | reading and writing every ZIP archive, all platforms; candidate, verify |
| basisu | texture_transcode, cooker | KTX2 writing, web transcoding (SIMD-only build, in a worker), native BC7, BC5 and BC4 encoding, PNG and JPEG decoding; ADR-042, ADR-035; pinned v3.0 (verify) |

## Approved by the human

Rules for these libraries are in AGENTS.md. Each one is used only as those rules allow.

| Library | Why it is listed |
|---|---|
| sdl3 | approved by human |
| sdl_image | approved by human; not in the web build (ADR-042); desktop use to be confirmed by gui.md |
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

## Tool libraries (cooker and editor)

These are used by the cooker and the editor only (ADR-015, ADR-035). The only part of basisu in a web build is its transcoder (ADR-042, see the read table above).

| Library | Why it is listed |
|---|---|
| dxc | official binary, pinned version and SHA-256, run as a process; HLSL to SPIR-V (ADR-015); verify version |
| spirv_cross | library from DiligentCore/ThirdParty; SPIR-V to GLSL 330 core and GLSL ES 300 (ADR-015) |
| jinja2cpp | template engine of shader_gen, decided 2026-12-25 (Q-017 closed) |
| tinygltfv3 | glTF and GLB import in the cooker; an unsupported extension is a cook error that names it; approved by human; licence check before first use (verify) |
| MikkTSpace | tangents when a glTF has none; candidate, licence check before first use (verify) |
| meshoptimizer | vertex order and cache optimisation in cooker only; no codec in the runtime (resource_formats); candidate, verify |

