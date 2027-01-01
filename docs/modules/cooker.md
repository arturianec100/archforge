# Module: cooker

Contract only. Headers and .cpp files are written from this doc by an implementation agent.
Limit: 300 lines.

## Requirements (from the human)
- The cooker is a static library, `archforge_headless`, with no graphics dependency. The editor and the headless executable call the same library. There is no separate cook tool. (confirmed 2027-01-01)
- Input formats in v1: PNG and JPEG, glTF 2.0 with external .bin and images, and GLB. Audio is not cooked in v1. (confirmed 2027-01-01; JPEG per the answer of 2026-12-31)
- A glTF extension the cooker does not support is a cook error that names the extension. (confirmed 2027-01-01)
- A texture's role is set in the `.meta` of its file: one role per file, from a closed set (Colour, Orm, Normal, MaskRa, MaskR). A new role is a code change in three places: the enum, the format chain (ADR-042) and the shader read. (confirmed 2027-01-01)
- Native textures: BC7 for Colour and Orm, BC5 for Normal and MaskRa, BC4 for MaskR. Web textures: KTX2, UASTC 4x4 by default, or ETC1S, chosen per texture in `.meta`. (confirmed; ADR-035, ADR-042)
- MaskRa: R in R, A in G on every target. (confirmed 2027-01-01; Q-044)
- The nodes, clips and materials of a glTF are chosen in the editor and stored in `.meta`. Every clip of a selected source is cooked unless deselected. No name filters. (confirmed 2027-01-01)
- Mesh flags: float32 attributes only by the author's flag; 32-bit indices above 65535 vertices or by flag. (confirmed; resource_formats)
- The output folder of a release is asked for when a release build starts, and given by `--out` on the command line. It may not contain the project folder or lie inside it. (confirmed 2027-01-01)
- Pool size: max(1, hardware_concurrency / 2). `cook.workers` and `--workers` override it. (confirmed; ADR-040)
- Warnings never fail the cook. (confirmed 2027-01-01)
- The start list and the cook settings live in the project file `archforge.project`. (confirmed 2027-01-01)
- Collision primitives (box, sphere, capsule) are parameters of a component. Collision hulls from meshes are not in v1. (default 2027-01-01)
- Tangents come from the glTF. When a glTF has none, MikkTSpace computes them. (default 2027-01-01)
- Texture size limits: 4096 px for web, 8192 px for native. (default 2027-01-01)
- The cook report goes to `<out>/cook-report.json`. It is on by default; `cook.report` turns it off. (default 2027-01-01)
- Chunk membership follows bundles.md. (decided 2026-12-31)

## Purpose
Turns the project's sources (PNG, JPEG, glTF, GLB, `.res` and `.scn` files) into the cooked files that bundles packs and resource_loader reads: native and web textures, meshes, skeletons, clips, hulls, Resource files in CBOR, shader packages (through shader_gen), and the chunk plans. Writes the cook report.
It is NOT the file formats (resource_formats, resource, bundles, shader_gen), NOT loading (resource_loader), NOT web transcoding in the browser (texture_transcode), NOT the editor UI (editor), NOT audio (not in v1), NOT texture atlases (Q-043, after v1).

## Public API
- `CookRequest`: project folder; mode (Release or Dev); target (Native or Web); output folder (Release only); workers (optional int32_t); report (bool); `register_game_types` (a function that registers the game's Resource and component types, B34); optional list of paths for an incremental Dev cook.
- `cook(CookRequest, ProgressFn, CancelFlag) -> CookResult`: synchronous. ProgressFn receives done and total counts as int32_t. CancelFlag stops the cook at the next step.
- `CookResult`: `ok` (bool), `diagnostics` (list of CookDiagnostic), `report` (CookReport, present when report is on).
- `CookDiagnostic`: severity (Error or Warning), code (CookError or CookWarning), file (text), resource (ResourceId or none), text (English).
- `CookError` (enum class): ProjectMissing, OutputMissing, OutputInsideProject, UnsupportedGltfExtension, MalformedSource, MissingRole, UnknownRole, TooLargeTexture, DuplicateId, DuplicateSceneName, NotFound, UnknownTag, EncoderFailed, ShaderToolHashMismatch, ShaderToolFailed, WriteFailed, Cancelled.
- `CookWarning` (enum class): UvRangeNarrow, MetaCreated, NodeRemoved, UnsupportedSource, ChunkOverSize.
- `CookReport`: one ChunkReport per chunk (name, target, file bytes, resource count, payload bytes by kind, bytes of resources that also lie in other chunks) and one SceneReport per scene (name, bytes reached through the graph).
- `ImportSettings`: declared in resource_loader (its format, ADR-032). The cooker reads it. Fields are listed in Design rules.

## Consumer summary
For the editor, archforge-headless and later automation (MCP). Game code never calls the cooker.
- `cook` is synchronous and runs on the calling thread. It returns a CookResult; it never raises a check failure for bad input (B31, B32).
- Release: the output folder is required and must not contain or lie in the project folder (B2, B3).
- Dev: the editor's save calls `cook` in Dev mode for the changed resource and its dependents (B35).
- A failed release cook changes no file of the output folder (B31).
- A scene with game components needs the game's type registration in the request (B34).
- The cook uses no GPU API and needs no display (B38).
- Same inputs and tools give the same bytes, whatever the pool size (B28, B30).

## Threading model
`cook` runs on the calling thread. Its parallel work (texture encoding, glTF decoding, tangents, shader compilation per variant) runs in a pool from the workers module (ADR-040), one pool per cook. The same thread count is given to the basisu encoder. The graph and all writes run on the calling thread, and vfs calls happen there (vfs B14). The cooker creates no thread of its own. Portal games never link this library. Agrees with docs/constraints.md.

## Behavior rules
- B1: The cook reads only the project folder and the output folder. It writes only the output folder (Release) or `.cache/` and `.meta` files of the project (Dev).
- B2: The output folder and the project folder must not contain each other. Otherwise the cook fails with OutputInsideProject before it reads any input (confirmed).
- B3: A Release cook without an output folder fails with OutputMissing (confirmed).
- B4: Binary sources are read from `binassets/` (ADR-038). PNG, JPEG, glTF and GLB are cooked. Any other binary source is skipped with warning UnsupportedSource that names it (confirmed: audio is not in v1).
- B5: A glTF whose `extensionsRequired` or `extensionsUsed` lists an extension the cooker does not support fails with UnsupportedGltfExtension. The message names the file and the extension (confirmed).
- B6: A source without `.meta` gets a new `.meta` with default settings and warning MetaCreated (resource_loader B20) (default).
- B7: Meshes: positions are unsigned 16-bit fractions of the AABB; UVs are 16-bit fractions of the UV range; normals and tangents are octahedral; skin weights are 8-bit values summing to 255 (resource_formats B4, B5, B8, B19).
- B8: A float32 attribute is written only when the mesh's `float32` flag is set (resource_formats B6). The cook never changes a format by itself.
- B9: A UV range that does not fit 16 bits at the texture's width gives warning UvRangeNarrow. The format stays the same (defaults.md, resource_formats B5).
- B10: Index width is 16 bits when the vertex count is at most 65535, otherwise 32 bits. The `index32` flag forces 32 bits (resource_formats B7).
- B11: Vertex order is optimised for the GPU with meshoptimizer. The output has no vertex codec (resource_formats).
- B12: Tangents come from the glTF when present. Otherwise MikkTSpace computes them (default).
- B13: Only selected nodes, clips and materials are cooked. A deselected clip is in no chunk (confirmed).
- B14: Collision primitives are read from scene components. Collision hulls are not built from meshes in v1 (default).
- B15: A texture without a role fails with MissingRole. A role outside the closed set fails with UnknownRole (default).
- B16: Native textures: the format follows the role (Design rules, ADR-035). Every texture payload has its full mip chain (resource_formats B11). basisu encodes in process.
- B17: Web textures: KTX2 with the codec of the `.meta` (Uastc by default, or Etc1s). The Normal role uses basisu's normal map mode. The MaskRa role is encoded with R as the first channel and A as the second (verify the basisu option). Every KTX2 file has its full mip chain (ADR-042).
- B18: A texture wider or higher than the limit of its target fails with TooLargeTexture: 4096 px for web, 8192 px for native (default).
- B19: MaskRa holds R in R and A in G on every target (confirmed). The cook test decodes each output and checks the channels (Q-044).
- B20: Reach: the cook builds the graph from `.res` and `.scn` files through reflection. Edges are ResourceRef fields, nested resources, and ResourceRef values inside component values (resource.md). An EntityRef is not an edge.
- B21: A scene's chunk name is its base name, with characters outside the chunk grammar replaced by `_`. Two scenes with one name fail with DuplicateSceneName (bundles, chunk rule).
- B22: Each path in `cook.start` is a root of the start chunk, together with everything it reaches. A path that does not exist fails with NotFound (bundles, chunk rule).
- B23: A resource that no scene reaches and that is not in the start set goes to `unreferenced`. The rest of the chunk rule is in bundles.md, and the cook follows it.
- B24: Release: Resource files (`.res`, `.scn`) are written in CBOR, without extension, named by their ResourceId in 13 hex digits (ADR-036, ADR-037). Dev: they stay JSON in the project.
- B25: A nested resource keeps its id. When the cook gives a new id to a nested resource from a glTF, it adds an entry to `nested_ids` of the source's `.meta` through resource_loader's `save_nested_ids` (resource_loader B29). It changes no other field. An entry whose node or clip is gone is removed with warning NodeRemoved, and its id is not reused (decided 2027-01-02; ADR-038 exception).
- B26: Two inputs with one ResourceId fail with DuplicateId, and the message names both files (ADR-036).
- B27: A cook key is a 64-bit hash over: every input file of the resource (its bytes, external `.bin` and images, and its `.meta`); the tool versions (basisu, tinygltfv3, MikkTSpace, meshoptimizer, spirv_cross, the DXC SHA-256); and the cooker's format version. A resource whose key is unchanged is not cooked again. The key sits next to the payload in `.cache/` (default).
- B28: Output is deterministic: no timestamps, sorted tables, and results ordered by ResourceId (ADR-040, resource B5, bundles B15).
- B29: All parallel work goes through the workers module (ADR-040). The pool size is max(1, hardware_concurrency / 2), or the value of `cook.workers` or `--workers`. The same count is given to basisu. The cooker creates no other thread (confirmed).
- B30: The pool size does not change the output (B28).
- B31: An error fails the cook (ok is false). A failed Release cook changes no file of the output folder. The report is still written when report is on (default).
- B32: A warning never fails the cook. Warnings are UvRangeNarrow, MetaCreated, NodeRemoved, UnsupportedSource and ChunkOverSize. ChunkOverSize is raised when a chunk's file is larger than `cook.chunk_warn_mb` (default 20 MB) (confirmed; default for the limit).
- B33: The report is JSON at `<out>/cook-report.json`. It lists each chunk (name, target, file bytes, resource count, payload bytes by kind, bytes of resources that also lie in other chunks), each scene (bytes reached), and all diagnostics (default).
- B34: The cook calls `register_game_types` before it reads any `.res` or `.scn`. Without it, an unknown tag fails with UnknownTag (resource B9) (default).
- B35: A Dev cook (the editor's save) cooks the changed resource and every resource with a graph edge to it. It writes payloads to `.cache/` and updates the index through resource_loader's note_saved (resource_loader B21) (default).
- B36: When the editor opens a project, a Dev cook fills missing payloads for the editor's target only (default).
- B37: The cook asks shader_gen for each shader package of the project. DXC runs under shader_gen B27, with its SHA-256 check. A project without shaders never runs DXC (ADR-015).
- B38: The cook uses no GPU API and needs no display (ADR-041).
- B39: The cook writes through vfs (ADR-026). The output folder is opened as a vfs backend. The cook uses no call that exists only on one operating system (confirmed: portable from the start).
- B40: The cook's own loop runs on the calling thread. vfs callbacks are delivered there (vfs B14) (default).
- B41: The output layout follows bundles.md: one archive with the payloads and manifest for native; chunk files for web (`<name>.zip`, and `<name>_tex.zip` for textures).

## Design rules
- Library target `archforge_headless`; sources in `editor/cooker/` (default, decided before this doc). It links `archforge_render_types` and never Diligent (ADR-041).
- Libraries: basisu (encoder part only), tinygltfv3, MikkTSpace (licence check before first use), meshoptimizer, spirv_cross and jinja2cpp (through shader_gen), DXC as a process (through shader_gen). See libs/README.md.
- Executables (ADR-041): `archforge_cli` builds the file `archforge-headless` and links `archforge_headless` only. `archforge_editor` builds the file `archforge`. Names are proposals; both file names are set in one place (OUTPUT_NAME).
- Command line: `archforge-headless cook --project <dir> --out <dir> [--target native|web] [--workers <n>] [--report on|off]`. Defaults: target native, report on. Option names are proposals.
- `archforge.project` is read through config (config.md). Keys: `cook.start` (list of `res://` paths), `cook.workers` (optional integer), `cook.report` (bool, default true), `cook.chunk_warn_mb` (number, default 20).
- ImportSettings (`.meta` of a source, format in resource_loader): `id`; `role` (required for textures); `codec` (Uastc or Etc1s, default Uastc, web only); `mesh` with `float32` and `index32`; `select` with the lists `nodes`, `clips`, `materials` (names as in the glTF); `nested_ids` (list of kind, name and id; kind is one of Mesh, Skeleton, Clip, Hull, Material, Texture).
- Role text in `.meta` uses the enum spelling exactly: Colour, Orm, Normal, MaskRa, MaskR.
- Diagnostics are written in English. They go to the log on topic `resources` and into the report.
- Errors are returned in CookResult. Check (ADR-009) is used only for a broken invariant inside the cooker.
- Paths are compared on canonical form, through vfs (B2). No operating-system-only call.
- The dev cache `.cache/` of the project serves Dev and Release alike. Release output never receives the cache (default).
- Chunk plans are computed after all resources are cooked, and written by bundles' writer.
- Graph and cook keys are per resource; a resource's files never depend on another resource's bytes, except through its graph edges, which are stored as ResourceIds.

## User messages
None. Diagnostics are for the developer, not the player.

## Test strategy
doctest, `tests/cooker_test.cpp` (ADR-010). Not in any web build. Fakes: an in-memory vfs for the project and for the output folder; a fixture project under `tests/fixtures/cooker/` (a small PNG, a glTF with external `.bin` and image, a GLB, `.res` and `.scn` files that form a graph); a fake process runner for DXC that counts calls and returns canned SPIR-V; a fake hardware-concurrency query; a counting wrapper around the basisu encoder. The real basisu, tinygltfv3 and MikkTSpace are used for texture and mesh tests.
- B2, B3: output inside the project fails before any input is read (counting vfs); a missing output folder fails (B3).
- B4, B5: a `.wav` in `binassets/` is skipped with UnsupportedSource and the other sources are cooked. A glTF with an unsupported extension in `extensionsRequired` and another in `extensionsUsed` each fail with a message that names it.
- B6: a source without `.meta` gets one with defaults and one MetaCreated warning; a second cook does not warn again.
- B7 to B10: golden mesh bytes for a quad and for a 70 000-vertex mesh (32-bit indices); float32 flag gives float32 attributes; a UV range of 1000 at 2048 px does not warn, a range of 1000 at 32 px warns, and the format is unchanged in both (B9).
- B12: a glTF with tangents keeps them; without tangents, MikkTSpace output matches a reference within tolerance.
- B13: a deselected clip is in no output file.
- B15, B16, B17: a texture without role fails with MissingRole; role "Gloss" fails with UnknownRole; a Colour texture is BC7 and a Normal texture is BC5 in the native output; web KTX2 header reports the codec of `.meta`, the mip count is full, and the Normal map flag is set.
- B18: 4097 px on web fails with TooLargeTexture; 4096 px passes; 8193 px on native fails.
- B19: a MaskRa texture is decoded after the cook; R and A match the source within the PSNR threshold set in the test (Q-044).
- B20 to B23: a texture reached by two scenes is in both chunks, and its bytes are in the report as shared; a mesh reached only through `cook.start` is in `start`; an orphan is in `unreferenced`; two scenes with one base name fail with DuplicateSceneName; a missing start path fails with NotFound.
- B24: release Resource files are CBOR, have no extension, and are named by their ResourceId hex; dev files are JSON.
- B25: a nested id is kept across two cooks; removing its node from the glTF removes the entry with NodeRemoved; the removed id is not handed out again.
- B26: two sources with one ResourceId fail with DuplicateId naming both.
- B27: changing one byte of an external `.bin` recooks only the resources that use it (encoder call count checked).
- B28, B30: two cooks of one project, with 1 and 4 workers, give identical bytes for every output file.
- B29: a hardware query of 16 gives a pool of 8; 0 gives 1; `cook.workers` of 7 gives 7.
- B31: a failing release cook leaves an existing output file unchanged; the report is written.
- B32: with `cook.chunk_warn_mb` set to 1, a chunk above that size warns ChunkOverSize.
- B33: golden report JSON for the fixture project; the shared bytes equal the file bytes of the shared texture.
- B34: an unknown tag fails with UnknownTag without the registration; with the fake registration the cook passes.
- B35: a Dev cook of one changed file recooks it and its dependents only.
- B37: a project without shaders never calls the DXC runner; a wrong SHA-256 gives ShaderToolHashMismatch and the runner is not called.
- Checked outside doctest: the headless executable's dynamic dependencies contain no graphics library (CI, `ldd` on Linux; ADR-041); the cook builds with no POSIX-only call (CI build on Windows when the Windows build exists).

## Decisions
- Global ADRs followed: ADR-006, ADR-007, ADR-009, ADR-010, ADR-012, ADR-015, ADR-026, ADR-027, ADR-035, ADR-036, ADR-037, ADR-038 (the `.meta` format), ADR-040, ADR-041, ADR-042.
- Module decisions, 2027-01-01 (no ADR): the cook is a library in archforge-headless; the inputs and their limits; MaskRa channel layout (Q-044, checked by B19); collision primitives as component parameters; the closed role set; the `.meta` fields; cook key and cache location; the report and its default; the warning list; the game registration (B34); the output folder rule.
- ADR-038 exception (2027-01-02): the cook writes only the `nested_ids` field of a `.meta`, through save_nested_ids. The editor writes the other import settings. Decided; no open question remains here.
- Not in v1: texture atlases (Q-043), collision hulls from meshes, audio, HDR input (Q-045).
- Q-044 stays open until the cook test of B19 passes; then it is closed by ADR-042 text.

