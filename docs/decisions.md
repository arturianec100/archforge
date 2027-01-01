# Decisions: rules of global decisions

Only global decisions are recorded here: any coding task can break them. This file holds the rule text only.
Reasons, rejected options and revisit conditions are in docs/decisions-why.md (not in agent packs), under the same ID.
A decision about one module has no ADR: its rules live in its module doc (docs/modules/<name>.md).
Superseded ADRs keep only their index line; their reasons stay in decisions-why.md.

Index (one line per ADR, newest last):

| ID | Title | Status | Modules |
|---|---|---|---|
| ADR-003 | Ownership and smart pointers | recommendation | all |
| ADR-004 | Default containers | accepted | common |
| ADR-005 | Error handling | superseded by ADR-009 | all |
| ADR-006 | Namespaces | accepted | all |
| ADR-007 | Global state: free functions, no singletons | accepted | all |
| ADR-009 | Error handling: check never traps | accepted | all |
| ADR-010 | Test framework: doctest | accepted | all |
| ADR-012 | Fixed-width integer types in arf | accepted | common, all |
| ADR-013 | Input through SDL3 on all platforms | accepted | input, platform, eventloop |
| ADR-014 | Diligent Engine for rendering on web and desktop | accepted | renderer (planned) |
| ADR-015 | Shader source language: HLSL, compiled by DXC | accepted | shader_gen, renderer |
| ADR-016 | Annotated fields: attributes beside the field | accepted | reflection, all |
| ADR-017 | Reflection stack | superseded by ADR-024 | reflection, all |
| ADR-018 | Accessors: plain overloads | accepted | all |
| ADR-019 | Stable ids are 64-bit | superseded by ADR-028 | common, all |
| ADR-020 | Floating-point flags: fast-math with NaN detection kept | accepted | all |
| ADR-021 | Math conventions: Godot 4.8 names, right-handed, column vectors | accepted | math, all |
| ADR-022 | Check groups and check macros | accepted | logging, all |
| ADR-023 | Transform3D stores Basis and origin, as Godot | accepted | math, scene, serialization, renderer, all |
| ADR-024 | Runtime reflection: entt::meta with checked helpers | accepted | reflection, all |
| ADR-025 | VFS paths and schemes (amended 2026-12-26: remote://) | accepted | vfs, bundles, all |
| ADR-026 | VFS access rules: read-only game data, atomic whole-buffer writes | accepted | vfs, all |
| ADR-027 | Asset format versions per type; migration chain (editor only) | accepted | serialization, resource, editor, all |
| ADR-028 | 32-bit stable ids (replaces ADR-019) | accepted | common, reflection, serialization, all |
| ADR-029 | Entity references in files: NodePath | accepted | ecs, scene_loader, savegame, editor_state, all |
| ADR-030 | Colour pipeline: linear HDR 3D, tone mapping, gamma UI | accepted | renderer, gui, shader_gen |
| ADR-031 | Sources of truth: game data stays in ECS, scene and resources | accepted | observables, gui, ecs, all |
| ADR-032 | File formats belong to the module that reads them (amended 2026-12-26) | accepted | all |
| ADR-033 | Render settings are strategic or numeric | accepted | renderer, render_extract, config, materials, shader_gen |
| ADR-034 | Light units and exposure | accepted | render_extract, renderer, shader_gen |
| ADR-035 | Textures: native payloads cooked; web textures in ADR-042 | accepted | resource_formats, renderer, materials, shader_gen, cooker |
| ADR-036 | Resource identity, names and cache keys | accepted | resource, bundles, resource_loader, cooker, editor |
| ADR-037 | Resource: any registered class saves and loads | accepted | resource, reflection, serialization, materials, scene_loader |
| ADR-038 | binassets/ is part of the project tree; .meta holds ids and import settings | accepted | editor, cooker, resource_loader |
| ADR-039 | ResourceRef holds a slot and counts holders | accepted | resource, resource_loader |
| ADR-040 | Threads: cook pool and transcode worker | accepted | cooker, workers, texture_transcode, constraints |
| ADR-041 | Two executables: full editor, and headless without graphics libraries | accepted | editor, cooker, all tools |
| ADR-042 | Web textures: KTX2, transcoded in a worker | accepted | texture_transcode, renderer, resource_formats, bundles, shader_gen, cooker |

Rules:
- One decision per entry. Rule text only: what the code must do or must never do. Max 10 lines per entry.
- Options, reasons and revisit conditions are not written here. They go to docs/decisions-why.md under the same ID.
- A recommendation is a default that a module may depart from, with a reason in its module doc. Every other accepted entry binds every coding task, except where its own text names a module departure.

## ADR-003: Ownership and smart pointers
Recommendation only: a module may depart from it, with a reason in its module doc.
- Preferred order: value, std::unique_ptr, handle (common, handle<Tag>), std::shared_ptr. std::weak_ptr is used with shared_ptr. T* and T& mean "does not own".
- std:: pointer types are written directly, with no aliases. Third-party types may appear in public APIs. C libraries are wrapped in std::unique_ptr with a custom deleter. Asset ownership is decided per module.
- Loaded resources are owned by their slot and counted by ResourceRef (ADR-039).

## ADR-004: Default containers
- STL by default. Instead of std::map and std::unordered_map use boost::unordered_flat_map or boost::container::flat_map (verify versions and header-only status).
- Boost is allowed only as separate header-only libraries. Containers are reached through aliases in common, one small header per container.

## ADR-006: Namespaces
- A type lives in `arf` if a reader who knows its name and the module list can determine or guess its owning module. Otherwise it lives in `arf::<module>`.
- A free function follows the same rule. A module may state in its doc that all its free functions live in `arf::<module>` (a module decision).
- What a header must expose but other modules must not use lives in `arf::<module>::detail`. Fakes and null implementations live in the namespace of what they replace.

## ADR-007: Global state: free functions, no singletons
- No singleton classes: no `instance()` or `get()` static getters. This holds for every module, with no departure.
- Default: state that exists once per process is hidden in its module and used through free functions in `arf::<module>` (ADR-006). Anything that can have several instances is a class, passed by reference.
- A module doc may depart from the default. The departure is written in its Design rules and confirmed by the human in its Requirements. It states: the state it departs from; why passing by reference does not work there; how the current context is opened and closed (for an implicit context: a named scope that nests, and a call outside any scope is a check failure that returns empty or a safe value); how a test installs a second context or a fake.
- A departure keeps the module's threading rules and never makes its state reachable from another thread.
- A fake is installed through a setter function of the module; a test restores the default at its end. A departure uses the same rule.

## ADR-009: Error handling: check never traps
- No exceptions: no throw, no try/catch. The build uses -fno-exceptions.
- Outside data failures: `std::optional`, or `expected` (alias in common, verify) when the reason matters, used up to the border with gameplay code.
- Bad input the caller cannot know beforehand (stale handle): return empty. The module doc says so.
- A contract violation: `check` (module logging, header check.h) logs and returns false in every build. It never traps and never crashes. The caller returns a safe value.
- Release wasm strips message and condition text (ARF_STRIP_MESSAGES). The return value stays the same.

## ADR-010: Test framework: doctest
- All tests use doctest: a git submodule, header-only, tag pinned in libs/doctest.md (verify).
- Tests check behavior only. No test checks a trap, a process exit or a crash (ADR-009). Build without exceptions: doctest is configured for -fno-exceptions (verify the define name).

## ADR-012: Fixed-width integer types in arf
- engine/common/numtypes.h brings int8_t to int64_t, uint8_t to uint64_t, size_t, ptrdiff_t, intptr_t and uintptr_t into arf with using-declarations.
- Code and documents write these names unqualified: no std::, no arf::. This holds in engine code, game code, module docs, ADRs and chat answers. Plain int stays where the width does not matter.

## ADR-013: Input through SDL3 on all platforms
- Keyboard, mouse, gamepad and touch input is read through SDL3 on desktop and on web. No emscripten input callbacks are registered for input.
- Input is dropped while a drop reason from modules/input.md (B3) is set. Game code reads no input while any pause reason is set. The GUI receives input during every pause, except where B3 drops it.
- The desktop pumps SDL events in an on_turn_begin callback that platform registers. Web makes no pump call.

## ADR-014: Diligent Engine for rendering on web and desktop
- Diligent Engine is the rendering library for web (WebGL2 only) and desktop Linux. We use our fork; its changes are listed in libs/diligent.md.
- Desktop uses the OpenGL backend first. Desktop and web share the HLSL source (ADR-015). Vulkan is added later.
- M2 and M3 (constraints.md) are measured with release flags on a minimal example (a lit cube on a floor in a window, with a turning camera) on the Nokia 5.4. If one fails, this ADR is reviewed before the renderer grows.

## ADR-015: Shader source language: HLSL, compiled by DXC
- HLSL is the only shader source. DXC compiles it to SPIR-V and expands macros before compiling. SPIRV-Cross translates SPIR-V to GLSL 330 core (desktop OpenGL) and to GLSL ES 300 (web).
- Shader compilers and translators run only in the editor and the cooker. No game build, web or desktop, contains them.
- A shader package holds one payload per target of its build. The loader picks the payload for the device's target. The browser receives only compiled payloads.
- WGSL is outside v1. A WGSL payload needs a new decision.

## ADR-016: Annotated fields: attributes beside the field
- A reflectable field carries its attributes as NTTP of `annotated<T, Attrs...>`. `annotated` holds only the value: `sizeof(annotated<T, ...>) == sizeof(T)`, checked by static_assert in its header.
- Implicit conversion to `T&` and `const T&`; assignment from `T`. Generic code takes a field's plain type with `strip_annotations_t<T>`. Attribute strings use `fixed_string`, never std::string_view.

## ADR-018: Accessors: plain overloads
- Getter `x()`, setter `x(value)`, field `x_` (docs/conventions.md, Accessors). `annotated` carries attributes only. It is not an accessor mechanism.

## ADR-020: Floating-point flags: fast-math with NaN detection kept
- Every build (debug, release, tests; web and desktop) uses `-ffast-math -fno-finite-math-only` (verify the flag order on emcc). The third-party basisu targets are the exception: they are built without -ffast-math and with -ffp-contract=off (libs/basisu.md).
- Code does not depend on strict IEEE evaluation order or on exact bits. The checks of groups MATH_HOT and MATH_REST (ADR-022) keep NaN detection in every preset where their group is on.

## ADR-021: Math conventions: Godot 4.8 names, right-handed, column vectors
- Right-handed system, Y up, -Z forward for camera and light. Meters and seconds. Angles in radians.
- Column vectors. For matrices and quaternions, `a * b` applies `b` first; `q * v` rotates `v`. Quaternion xyzw, Hamilton convention.
- Names of types, functions and methods follow Godot 4.8 (docs/conventions.md, Names). No handedness or up-axis template parameter. Conversions from other tools happen at import.

## ADR-022: Check groups and check macros
- Each check belongs to a group. Each group is declared in CMake with `arf_check_group(name)` on engine target `archforge_engine`, which creates option `ARF_CHECK_<name>`, default ON, passed as a define set to 1 or 0.
- Four macros in check.h: `ARF_CHECK_IN_TO(target, group, cond, ...)`, `ARF_CHECK_TO(target, cond, ...)`, `ARF_CHECK_IN(group, cond, ...)`, `ARF_CHECK(cond, ...)`. The short forms pass `main()` as target. `ARF_CHECK` and `ARF_CHECK_TO` use group ALWAYS, which is always 1.
- A check whose group is 0 yields true and does not evaluate its condition or its target. A group name that is not declared is a compile error. Checks on hot paths belong to group MATH_HOT, which presets turn off in release.
- The macros are ternary expressions, not `if constexpr`, because a check is used inside expressions. `ARF_STRIP_MESSAGES` (ADR-009) is unchanged.

## ADR-023: Transform3D stores Basis and origin, as Godot
- Transform3D is a Basis (three columns) and an origin. Scene, saves and GPU upload data use this layout.
- A TRS view (quaternion, scale) is a conversion function, never a storage layout. The layout is not a build define.

## ADR-024: Runtime reflection: entt::meta with checked helpers
- Runtime reflection is entt::meta. Modules and games may call entt directly. `reflect` still describes aggregates at compile time.
- reflection provides checked_get, checked_set, checked_call, get_by_path, set_by_path and call_by_path: thin functions over entt::meta with no storage and no type erasure of their own. They report failures with check (reflection B7, B21).
- Classes with private state register in their .cpp through the entt::meta factory. describe<T> is not used. Attributes are not entt properties: they are stored as custom data per type, field and attribute, found by stable id (reflection B17 to B20).

## ADR-025: VFS paths and schemes
- Four schemes: `res://` (game data), `user://` (saves, settings), `cache://` (disposable data; the engine may remove it when quota is short), `remote://` (web builds only, read-only: files at a base URL of the page's origin). Case-sensitive in every scheme.
- `res://` and `remote://` segments: ASCII letters, digits, `_`, `-`, `.`. `user://` and `cache://` segments: letters, marks, decimal digits, `_`, `-`, `.`, space; stored and compared in NFC; no emoji and no symbols.
- No `.`, `..`, empty segments, `\`, NUL or control characters. A path from data that breaks the grammar gives `InvalidPath`. A path written in code that breaks it fails check.

## ADR-026: VFS access rules: read-only game data, atomic whole-buffer writes
- `res://` is read-only in the game and read-write in the editor. The app sets this mode at startup.
- `write_file` replaces the whole file: a reader sees the old or the new content, never a mix. On web it is one IndexedDB transaction; on desktop it writes a temporary file and renames it over the target.
- Streaming writes are not offered now; they are added later as a new call, and existing callers do not change. `cache://` content may vanish at any time; callers handle `NotFound`.

## ADR-027: Asset format versions per type; migration chain (editor only)
- Each resource type (ADR-037) has an integer version, written in every file of that type. The game refuses a file whose type version differs from its build (SerError VersionMismatch). The game has no migration code.
- The editor holds the migration chain per type: one step per version, each converting version N to N+1, in debug and release editor builds only. Each step has a test on a saved sample of its version.
- Opening an older file applies the steps in memory; the disk changes only when the user saves. The first save of an old asset asks for one confirmation (default). The editor never runs git.

## ADR-028: 32-bit stable ids (replaces ADR-019)
- `hashed_string::hash_type` is 32 bits (entt default). No build define changes it. Stable ids in CBOR keys and in type tags are 32 bits.
- A collision among registered names is a check failure at registration in dev builds (reflection B14, B20). Stable id tests use a golden table of known values.

## ADR-029: Entity references in files: NodePath
- A reference to an entity in a file or in the editor is a NodePath: the names of entities from the scene root, relative (with `..`) or absolute. Sibling names are unique (ecs B11).
- Runtime code holds entt::entity. A path becomes an entity when the scene loads. Hot code uses no strings. Renaming or moving an entity changes its path; the editor repairs every NodePath to it in the scenes open at that moment. Closed scenes are not changed: a path that does not resolve is skipped with a warning and kept on save.
- editor_state keeps paths, not entity values, for undo of a destroyed and restored entity. Ids valid across processes are not decided here (Q-023).

## ADR-030: Colour pipeline: linear HDR 3D, tone mapping, gamma UI
- The 3D pass writes linear HDR values into one linear target. MSAA is resolved into a single-sample linear HDR target before post-processing.
- Post-processing runs once per frame, in this order: bloom (optional, renderer), then composition. Composition applies exposure (ADR-034), the Khronos PBR Neutral tone curve, and sRGB encoding in the shader, and writes the output target.
- Hardware sRGB encoding is not used on any output target. The output target is non-sRGB.
- UI is drawn onto the output after composition, in premultiplied gamma values. No sRGB decode or encode happens on UI paths. UI layers are non-sRGB targets.
- UI textures are sampled without sRGB decoding. 3D textures marked sRGB are decoded when sampled.

## ADR-031: Sources of truth: game data stays in ECS, scene and resources
- Game data (simulated or saved) lives in ECS components, scene nodes and resources. observables holds only UI-only state and values derived from those sources.
- The UI shows game data through bindings (gui) that read the source: sampled every frame, or updated by a change event from the source.
- No component field is an observable. Attributes (ADR-016) stay on plain fields.

## ADR-032: File formats belong to the module that reads them
- A Resource type's file format is the generic one of ADR-037. The module that declares the type declares no format of its own.
- Any other file format is declared by the module that reads it: its type, read function and write function live in that module's header.
- A module that writes such a file builds values of the reader's type and saves them through the reader's write function. It declares no format of its own.
- A format changes only in the reader's module.

## ADR-033: Render settings are strategic or numeric
- Each render setting is strategic or numeric, as recorded in config.md when the key is added. Strategic: selects shader variants, a pass set or a quality tier. Numeric: a value (size, count, distance, intensity, curve parameter).
- A strategic change takes effect at the next begin_frame through the rebuild path: pipelines of the affected passes are rebuilt, and materials reload when their variants change. Nothing else reloads.
- A numeric change takes effect from the next frame. A size change recreates the affected targets.
- A numeric setting is a value. It is never a choice between code paths in a shader.
- A quality tier is strategic. Its numeric values are defaults; a key set explicitly by a layer overrides them (config B15).

## ADR-034: Light units and exposure
- Point and spot light intensities are authored in lumens. Directional light intensities are authored in lux.
- render_extract converts on the CPU: point I = lm / 4π; spot I = lm / (2π (1 − cos θ_outer)). Directional lights are not converted. The result is colour × I, in candela (point, spot) or lux (directional).
- For point and spot lights the shader computes E = I × window(d / range) / d². The window function is chosen by the lighting aspect (strategic). range and window_power are numeric light fields.
- Exposure scales linear HDR by 1 / (1.2 × 2^EV100). EV100 comes from render.exposure_ev100 (default 15). It is applied in the bloom prefilter and in composition.

## ADR-035: Textures: native payloads cooked per target; web in ADR-042
- Native builds: the cooker writes one payload per target. The runtime never transcodes or encodes a native texture. Only 8-bit payloads in v1. Web textures: ADR-042.
- Native desktop: colour and ORM in BC7; normals and two-channel masks in BC5; single-channel masks in BC4. The cooker encodes them with basisu (libs/README.md).
- ORM is RGB: R is occlusion, G is roughness, B is metallic (glTF layout).
- ASTC is not used on desktop even when the driver reports it (Radeon: compute emulation). Format choice for desktop assumes Windows as the v1 target (constraints.md).
- A texture with no payload for the running target shows the placeholder and logs one line with the asset name.
- Procedural textures: the editor renders an instance to an 8-bit PNG; cook encodes that PNG like any texture. The runtime creates no procedural texture.

## ADR-036: Resource identity, names and cache keys
- Each resource has one ResourceId: a 52-bit number, stored as uint64_t with a value below 2^52. Data, bundles and cooked file names use it.
- A Resource file (`.res`, `.scn`) holds its ResourceId in its root as `id` (resource.md). A binary source under `binassets/` holds its ResourceId in a `.meta` file beside it (ADR-038).
- The name of a resource is its path from the project root with the `res://` scheme, for example `res://scenes/level1.scn` or `res://binassets/hero.png`. The file's place sets the name; the ResourceId is the identity.
- Data refers to resources by ResourceId only. Paths are not stored in data.
- Two resources with one ResourceId are a cook error. Two Resource files with the same base name and different extensions (`level1.scn` and `level1.res`) are a cook error.
- Cooked files are named by the ResourceId in hex (13 digits), with no extension.
- Each resource has one shared payload, or one payload per target. Targets: native (ADR-035) and web (ADR-042). The target is chosen once at startup and is visible only to the loader.
- Chunk membership is not decided here. The cooker decides it from the scene graph by the rule in docs/modules/bundles.md.
- The cache key is `cache://bundles/<build>/<target>/<chunk>.zip`. Old builds are removed (bundles B20).
- In dev, the cooked payloads of the current target are in `.cache/` of the project (not in git), with the index in `.cache/index.json` (resource_loader). Dev and release read through the same loader code; only the transport differs.

## ADR-037: Resource: any registered class saves and loads
- A class derived from `Resource` and registered in reflection is saved to and loaded from a file by engine code. User code writes no serialization.
- All reflected fields are saved, inherited ones included. Annotations (ADR-016) give editor hints and limits.
- A file stores only fields that differ from the class default. Changing a default changes every instance that does not override it.
- A nested resource is stored in its file with a local id. The same object referenced twice is stored once. Other resources are referenced by ResourceId (ADR-039) and resolved before the referring object is returned.
- A raw pointer field in a Resource class is a registration error. Handles, GPU objects and runtime state are not Resource fields.
- Each type has a stable tag name given at registration; renaming the C++ class does not change files.
- Source files are JSON. The extension gives the category: `.res` for resources, `.scn` for scenes. The tag gives the class.
- Each file holds its ResourceId in its root (ADR-036). Release copies are CBOR with the same structure, written by the cooker, with no extension.

## ADR-038: binassets/ is part of the project tree; .meta holds ids and import settings
- Binary sources (PNG, glTF, glb, audio and other binary files the import rules allow) live under `binassets/` in the project. A binary source outside `binassets/` is not imported.
- Each binary source has a `.meta` file beside it, named after the source with `.meta` appended. Its fields are the ResourceId (ADR-036) and the import settings of the source: the texture codec, flags per mesh, and the glTF nodes, clips and materials in use. Only the editor writes them, with one exception: the cooker writes the `nested_ids` field through save_nested_ids (resource_loader B29) and no other field.
- Git ignores `binassets/` except its `.meta` files, which it tracks.
- A `.meta` is created the first time a binary source is found without one: by a path load, or by the editor's project scan (resource_loader B20). Creation writes one warning. An id load never creates a `.meta`.
- The name of a binary source is its path from the project root (ADR-036). No setting names a root for `binassets/`.
- A missing file is reported with its ResourceId and its path. The engine does not skip it silently.
- The editor writes and reads `binassets/`; the cooker reads it and writes only the `nested_ids` field of a `.meta` (see the exception above). Results of GeneratedTexture go to `binassets/generated/<name>.png`.
- The dev index `.cache/index.json` is built only by the editor's project scan, on the user's request (resource_loader B21, B22).
- The engine and cooker know no sync tool. No garbage collection of `binassets/` in v1.

## ADR-039: ResourceRef holds a slot and counts holders
- A loaded resource lives in one slot of resource_loader. The slot is its only owner. There is no separate AssetRef.
- Before resolution, a ResourceRef<T> holds a ResourceId. Resolution gives it a slot (index and generation) and adds one holder. Copying adds one holder; destroying removes one.
- A slot's content is freed when its holder count reaches zero. Freeing a resource releases the ResourceRef fields it holds.
- A ResourceRef whose generation is stale reads as empty. A ResourceRef used after its loader is destroyed is a check failure (resource_loader B6).
- Hot reload replaces the content of a slot in place. Holders keep their ResourceRef and read the new content.
- A nested resource (ADR-037) is not a slot: its parent owns it.
- No memory eviction in v1.

## ADR-040: Threads: cook pool and transcode worker
- Portal games create no threads. The engine may create the desktop io thread (eventloop) and, on web, one Web Worker that runs texture_transcode (ADR-042). The main wasm module of a portal build uses no threads and no SharedArrayBuffer. A non-portal game may enable the workers module (ARF_WORKERS).
- Tool code (editor, cook, headless executable) and non-portal games may use the workers module. Its size is `max(1, std::thread::hardware_concurrency() / 2)`. hardware_concurrency counts logical CPUs: on the author's 8-core, 16-thread CPU it returns 16, so the pool is 8. Config key `cook.workers` and CLI option `--workers` override it. If the value is unknown or 0, the size is 1.
- CMake option `ARF_WORKERS` is ON for the editor and headless targets, OFF for portal game targets and the main wasm module, and OFF by default for other games.
- A library with its own pool (basisu) gets our size; it creates no second pool.
- Output does not depend on the pool size: results are ordered by ResourceId, and writers are deterministic (resource B5).

## ADR-041: Two executables: full editor, and headless without graphics libraries
- Two main executables. The editor executable links the full set, graphics included, and accepts every command. The headless executable links only the library `archforge_headless` and no graphics library: no Diligent, no GL, Vulkan or EGL, no SDL video or audio, no RmlUi. It has no window, uses the Null renderer (renderer B2) and runs commands only.
- The first command is `cook`. Other commands and MCP call the same libraries; the command line holds no cook logic.
- Names. CMake targets use underscores: the library `archforge_headless`, the executables `archforge_editor` and `archforge_cli`. Executable files use hyphens: `archforge` (editor) and `archforge-headless` (headless). A target name never equals a file name. Both file names are set in one place in the top CMakeLists (OUTPUT_NAME). The names are proposals; a rename changes that one place.
- CI builds both executables with ccache and checks the dynamic dependencies of the headless executable (ldd on Linux, the equivalent on Windows). A graphics library among them fails the build.

## ADR-042: Web textures: KTX2, transcoded in a worker
- Web builds store each texture once, as KTX2 with UASTC LDR 4x4 (default) or ETC1S (per texture, set in its `.meta`). Only LDR textures in v1; HDR is not decided.
- Transcoding runs in a Web Worker, in the module `texture_transcode`: basisu's transcoder as a SIMD-only wasm module. The main wasm never includes it and never uses threads.
- The shell HTML validates the transcoder bytes with `WebAssembly.validate` before it starts the main game. If the check fails, the shell shows the unsupported-browser page and starts no game.
- Each texture has a category: colour, ORM, normal, mask R+A or mask R. The transcoder takes the first format of the category's chain that Capabilities reports:
  - web desktop: colour and ORM BC7, BC3, ETC2 RGBA8; normal BC5, BC3, ETC2 RGB8; mask R+A BC5, BC3, ETC2 RGBA8; mask R BC4, ETC2 RGB8 (verify BC4 on desktop browsers);
  - web mobile: colour and ORM ASTC 4x4, ETC2 RGBA8; normal ASTC 4x4, EAC RG11, ETC2 RGB8; mask R+A ASTC 4x4, ETC2 RGBA8; mask R ASTC 4x4, EAC R11.
- ETC2 and EAC are part of WebGL2 (verify). The chains do not end in an uncompressed format.
- Two-channel layouts (normal, mask R+A) are not decided here; see the open question to be added.
- Transcoded blocks are stored in `cache://` per ResourceId and format (bundles B29). The KTX2 bytes of a chunk's textures are removed once all of them are stored (bundles B30).
- The cooker reads PNG and JPEG with basisu's own decoders and encodes KTX2 with basisu (libs/README.md).
