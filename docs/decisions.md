# Decisions (ADR log)

Only global decisions are recorded here: any coding task can break them. A decision about one
module has no ADR: its rules live in its module doc (docs/modules/<name>.md).
The reasons of removed ADRs are in git history.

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
| ADR-015 | Shader source language: HLSL, compiled by DXC | accepted | renderer (planned) |
| ADR-016 | Annotated fields: attributes beside the field | accepted | reflection, all |
| ADR-017 | Reflection stack | superseded by ADR-024 | reflection, all |
| ADR-018 | Accessors: plain overloads | accepted | all |
| ADR-019 | Stable ids are 64-bit | superseded by ADR-028 | common, all |
| ADR-020 | Floating-point flags: fast-math with NaN detection kept | accepted | all |
| ADR-021 | Math conventions: Godot 4.8 names, right-handed, column vectors | accepted | math, all |
| ADR-022 | Check groups and check macros | accepted | logging, all |
| ADR-023 | Transform3D stores Basis and origin, as Godot | accepted | math, scene, serialization, renderer, all |
| ADR-024 | Runtime reflection: entt::meta with checked helpers | accepted | reflection, all |
| ADR-025 | VFS paths and schemes | accepted | vfs, all |
| ADR-026 | VFS access rules: read-only game data, atomic whole-buffer writes | accepted | vfs, all |
| ADR-027 | Asset format versions and migration chain (editor only) | accepted | serialization, editor, all |
| ADR-028 | 32-bit stable ids (replaces ADR-019) | accepted | common, reflection, serialization, all |
| ADR-029 | Entity references in files: NodePath | accepted | ecs, scene_loader, savegame, editor_state, all |
| ADR-030 | Colour pipeline: linear 3D, gamma UI, encode at composition | accepted | renderer, rml_ui, shader_gen |
| ADR-031 | Sources of truth: game data stays in ECS, scene and resources | accepted | observables, ui_rml, ecs, all |

Rules:
- One decision per entry. Max 15 lines per entry. Agents read this file: keep it short.
- Only global decisions. A module decision never gets an entry here (docs/chats/architecture.md, rule 9).
- The entry owns the WHY. Module and lib docs own the resulting rules.
- Options are not listed. A rejected option that someone may propose again goes to "Rejected": one line with the reason.
- When superseded: delete the entry body, keep the index line, add a one-line reason.
- Every accepted entry here must be followed by every coding task. A recommendation is a default that a module may depart from, with a reason in its module doc.

---

Form of an entry and of an index line: docs/templates.md.

## ADR-003: Ownership and smart pointers

**Status:** recommendation (not a rule; a module may depart from it)
**Context:** Many modules share objects. Asset loading is asynchronous, so a
load can finish after the owner is gone.

**Recommendation:**
- Preferred order: value, std::unique_ptr, handle (common, handle<Tag>), std::shared_ptr.
  std::weak_ptr is used with shared_ptr.
- T* and T& mean "does not own".
- std:: pointer types are written directly, with no aliases.
- Third-party types may appear in public APIs (for example SDL_Window*).
- C libraries are wrapped in std::unique_ptr with a custom deleter.
- Asset ownership is decided per module (no shared rule).

**Why:** Standard types need no extra code and are known to agents and the human.
**Rejected:** own or intrusive smart pointer (only useful if shared_ptr proves too slow).
**Revisit if:** profiling shows shared_ptr is a cost.

## ADR-004: Default containers

**Status:** accepted
**Context:** std::map and std::unordered_map allocate per node and are slow. Games mostly look up and iterate.

**Decision:**
- STL by default. Instead of std::map and std::unordered_map use boost::unordered_flat_map or boost::container::flat_map (verify versions and header-only status).
- Boost is allowed only as separate header-only libraries.
- Containers are reached through aliases in common, one small header per container.

**Why:** Lookup and iteration dominate; flat tables are compact and fast. std::flat_map is C++23, so C++20 needs a library.

**Rejected:** STL containers only (slow maps); ankerl::unordered_dense (one more library).

**Revisit if:** the wasm size or build time of the Boost parts breaks the budget.

## ADR-005: Error handling

Superseded by ADR-009: `check` no longer traps in any build.

## ADR-006: Namespaces

**Status:** accepted
**Amended:** 2026-11-26 (rule for types and free functions)
**Context:** Names of all modules must not clash. Some modules keep process-wide state behind free functions (ADR-007).

**Decision:**
- A type (class, struct, enum, alias) lives in `arf` if a reader (a person or an LLM), knowing its name and the list of modules, can determine or guess its owning module. Otherwise it lives in `arf::<module>`. Examples: `handle` and `duration` in `arf`; `arf::logging::InitSettings`.
- A free function follows the same rule. A module may state in its doc that all its free functions live in `arf::<module>` (a module decision, not an ADR change).
- What a header must expose but other modules must not use lives in `arf::<module>::detail`.
- Fakes and null implementations live in the namespace of what they replace.

**Why:** Types keep short names. Functions that touch module state read better with the module name. Tests are not affected: fakes are plugged in by interfaces or by the module's setter (ADR-007).

**Rejected:** a namespace per module (longer code, awkward aliases from common); a module prefix in class names (ugly, no gain over one namespace).

**Revisit if:** name clashes between modules appear.

## ADR-007: Global state: free functions, no singletons

**Status:** accepted
**Context:** Loggers, time and the platform exist once per process. Godot-style singletons and global state hidden in functions are the two usual ways. Tests must replace them with fakes.

**Decision:**
- No singleton classes: no `instance()` or `get()` static getters.
- State that exists once per process is hidden in the module and used through free functions in `arf::<module>` (ADR-006).
- Anything that can have several instances is a class, passed by reference (a server may run several worlds in one process).
- A fake is installed through a setter function of the module. A test restores the default at its end.

**Why:** Same global state, less code, no pretence of an object. Classes stay for what can be multiplied.

**Rejected:** singleton classes (an extra layer, we have no scripting that needs them); objects passed explicitly everywhere (long parameter lists for logging and time).

**Revisit if:** resetting global state between tests becomes painful.

## ADR-009: Error handling: check never traps

**Status:** accepted
**Replaces:** ADR-005
**Context:** The editor is planned. A contract violation must reach the log where the developer sees it, without losing scene state, in every build.

**Decision:**
- No exceptions: no throw, no try/catch. The build uses -fno-exceptions.
- Outside data failures: `std::optional`, or `expected` (alias in common, verify) when the reason matters. Used up to the border with gameplay code.
- Bad input the caller cannot know beforehand (stale handle): return empty. The module doc says so.
- A contract violation: `check` (module logging, header check.h) logs and returns false in every build. It never traps and never crashes. The caller returns a safe value.
- Release wasm strips message and condition text (ARF_STRIP_MESSAGES). The return value stays the same.

**Why:** A crash in release hides where and in what state the code failed. A log entry keeps the state and shows the place in the editor log.

**Rejected:** trap in release (ADR-005; loses the state and the place of failure); exceptions (wasm cost, verify; unsafe in per-frame code).

**Revisit if:** violations are repeatedly missed because nobody reads the log, or a needed library cannot be built without exceptions (verify).

## ADR-010: Test framework: doctest

**Status:** accepted
**Context:** Module docs describe tests in "Test strategy", but no framework was chosen. Tests are written by agents from module docs and headers, so one framework must be known to all of them.

**Decision:**
- All tests use doctest. It is used as a git submodule, header-only (tag to be pinned in libs/doctest.md, verify).
- Tests check behavior only. No test checks a trap, a process exit or a crash (ADR-009).
- Build without exceptions: doctest is configured for -fno-exceptions (verify the define name).

**Why:** Chosen by the human, already connected with a test that runs. Header-only and light to compile (verify).

**Rejected:** Catch2, GoogleTest (reason not recorded; add one if known).

**Revisit if:** doctest does not build with -fno-exceptions on the pinned compilers, or test compile time becomes a bottleneck.

## ADR-012: Fixed-width integer types in arf

**Status:** accepted
**Context:** Code states the width of integers (asset ids, file formats, handles). The std:: spellings are long and would repeat in every file. Documents and agents tend to write the std:: spellings unless the names are fixed in one place.

**Decision:**
- engine/common/numtypes.h brings int8_t to int64_t, uint8_t to uint64_t, size_t, ptrdiff_t, intptr_t and uintptr_t into arf with using-declarations.
- Code and documents write these names unqualified: no `std::`, no `arf::`. This holds in engine code, game code, module docs, ADRs and chat answers (docs/conventions.md, Names).
- Plain int stays where the width does not matter.

**Why:** Shorter code, and one header controls the set. Using-declarations keep the std types, so there are no new types and no conversions. One spelling in every document keeps agents from drifting to std::.

**Rejected:** own integer typedefs (a second set of names for the same types); std:: spelling everywhere (verbose).

**Revisit if:** a platform needs a type that std does not provide.

## ADR-013: Input through SDL3 on all platforms

**Status:** accepted
**Closes:** Q-013; Q-015 (option B: desktop pumps SDL events in on_turn_begin, web makes no pump call)
**Scope:** global
**Context:** On web, one DOM input event reached both SDL and the emscripten input callbacks on the same canvas. Counts differed: 205 duplicate matches and 195 events seen by one side only on desktop Chrome, 0 matches and 400 on one side only on Android Chrome (spike, 2026-12-02). SDL3 fullscreen returned true on Android Chrome in a touch (F5).

**Decision:**
- Keyboard, mouse, gamepad and touch input is read through SDL3 on desktop and on web.
- No emscripten input callbacks are registered for input.
- Input is dropped while a drop reason from modules/input.md (B3) is set. Game code reads no input while any pause reason is set. The GUI receives input during every pause, except where B3 drops it.
- The desktop pumps SDL events in an on_turn_begin callback that platform registers. Web makes no pump call.

**Why:** One source of input on every platform, so no duplicate or missing events from two paths. The GUI keeps working during a pause, while the game waits.
**Rejected:** B, SDL on desktop and emscripten input on web: two paths on one canvas, and the counts did not match in the spike. C, SDL on desktop and emscripten fullscreen and mouse modes on web: in one frame the emscripten request failed after SDL had entered fullscreen (F4).
**Revisit if:** SDL3 input misses events on a target browser, or the emscripten SDL3 port changes its event path.

## ADR-014: Diligent Engine for rendering on web and desktop

**Status:** accepted
**Closes:** Q-002 (Q-003 removed: its fallback is not needed)
**Amended:** 2026-12-17 (where M2 and M3 are measured; desktop backend)
**Scope:** global
**Context:** Browser rendering needs a WebGL2 backend, and the renderer library affects every graphics module. A spike built Diligent with emscripten and drew a colored triangle and a textured quad in the browser (2026-12-03/04). Debug build, against an SDL-only build: wasm +151 KB raw, +49 KB brotli, about 0.5% of the 10 MB Good download budget. Release sizes, sizes with real assets and time to first frame on the Nokia 5.4 are not measured.

**Decision:**
- Diligent Engine is the rendering library for web (WebGL2 only) and desktop Linux.
- We use our fork of it. Its changes are listed in libs/diligent.md.
- Desktop uses the OpenGL backend first, so that desktop and web share one shader path (ADR-015). Vulkan is added later.
- M2 and M3 (constraints.md) are measured with release flags on a minimal example (a lit cube on a floor in a window, with a turning camera) on the Nokia 5.4. They are not measured on a released game: a game cannot be released before rendering works. If one fails, this ADR is reviewed before the renderer grows.

**Why:** It builds and draws in the browser, and its size cost is small against the budget in the debug build. A minimal example gives the numbers early.
**Rejected:** own GLES renderer (Q-003): a second backend to write, test and maintain, needed only if Diligent fails M2 or M3; measuring on a released game (circular: the game needs the renderer).
**Revisit if:** M2 or M3 fails on release and on the device, or re-applying the fork patches on each update costs more than it saves.

## ADR-015: Shader source language: HLSL, compiled by DXC

**Status:** accepted
**Closes:** Q-016
**Scope:** global
**Context:** Diligent takes HLSL for D3D and Vulkan. The emscripten build has no HLSL to GLSL translator (spike). Diligent ships an offline converter (HLSL2GLSLConverterLib, readme dated 2015 to 2018, no macro expansion, no implicit conversions) and DXC, glslang and SPIRV-Cross used by its own build. The browser cannot compile shaders.

**Decision:**
- HLSL is the only shader source that we write.
- DXC compiles all targets. For Vulkan and GLES it emits SPIR-V. DXC expands macros before compiling.
- For web, SPIRV-Cross translates the SPIR-V to GLSL ES 300. This runs offline at build time.
- HLSL2GLSLConverterLib is not used on any path.
- The browser receives only compiled variants. No compiler and no SPIR-V tools ship in the web build.
- WebGL2 is the only web target. WGSL is not in scope.

**Why:** One source and one compiler for all targets. DXC expands macros, which generated shader variants need. The converter's readme limits (no macros, no implicit conversions) and its age make it the weaker path.
**Rejected:** HLSL2GLSLConverterLib (no macro expansion, strict GLES typing, readme 2015 to 2018); GLSL 4.50 as source (a second source language, and D3D still needs a translation); GLSL ES as the only source (web-only, D3D needs a translation later).
**Revisit if:** SPIRV-Cross output fails the WebGL2 compile for our shaders, or DXC cannot emit SPIR-V for a feature we need.

## ADR-016: Annotated fields: attributes beside the field

**Status:** accepted
**Closes:** Q-018 (part: field attributes). The number was never written to open-questions.md; it is kept here for the record.
**Scope:** global
**Context:** Attributes of a field (range, unit, category, flags) must stay next to the field, so that a reader sees them where the field is declared. C++20 cannot read `[[...]]` attributes, so they cannot carry this data. Attributes written as static members after the field repeat the field name and need a macro. Spike `reflection_stack` (2026-12-11/12): `sizeof(annotated<float, ...>)` equals `sizeof(float)` with 0, 1 and 3 attributes and with a fixed_string attribute; `reflect` reports the field type as `annotated`, not unwrapped.

**Decision:**
- A reflectable field carries its attributes as NTTP of `annotated<T, Attrs...>`.
- `annotated` holds only the value: `sizeof(annotated<T, ...>) == sizeof(T)`, checked by `static_assert` in its header.
- Implicit conversion to `T&` and `const T&`; assignment from `T`.
- Generic code takes a field's plain type with `strip_annotations_t<T>`.
- Attribute strings use `fixed_string`, never `std::string_view`.

**Why:** Attributes sit at the field, and reads and writes of the field do not change.
**Rejected:** static member after the field (repeats the name, needs a macro); attribute macro (C++20 cannot read it); attributes only in a separate list (hard to see which field they belong to). A separate list stays for types we do not own.
**Revisit if:** C++26 `[[=...]]` annotations (P3394) are available on all three compilers and reflect reads them.

## ADR-017: Reflection stack

Superseded by ADR-024 (entt::meta used by name, checked helpers; describe<T> removed).

## ADR-018: Accessors: plain overloads

**Status:** accepted
**Closes:** Q-012
**Scope:** global
**Context:** A property proxy would allow `obj.x() = value`, but it changes the type of every member that uses it and adds a second wrapper style next to `annotated` (ADR-016).

**Decision:**
- Getter `x()`, setter `x(value)`, field `x_` (docs/conventions.md, Accessors).
- `annotated` carries attributes only. It is not an accessor mechanism.

**Why:** Plain overloads are easy for humans and agents, and they do not change member types.
**Rejected:** `property<Getter, Setter>` proxy (changes member types seen by `reflect` and generic code).
**Revisit if:** a second case appears that plain overloads cannot express.

## ADR-019: Stable ids are 64-bit

Superseded by ADR-028: stable ids are 32-bit. JSON cannot carry 64-bit ids exactly in every reader, and the collision risk at 32 bits was accepted.

## ADR-020: Floating-point flags: fast-math with NaN detection kept

**Status:** accepted
**Scope:** global
**Context:** The main target is the mobile browser, where speed is the first limit. `-ffast-math` is set for all code. It implies `-ffinite-math-only`, which lets the compiler assume no NaN exists and fold `isnan` to false. Then the NaN checks of ADR-022 silently do nothing. No measurement of the gain exists yet.

**Decision:**
- Every build (debug, release, tests; web and desktop) uses `-ffast-math -fno-finite-math-only` (verify the flag order on emcc).
- Code does not depend on strict IEEE evaluation order or on exact bits.
- The checks of groups MATH_HOT and MATH_REST (ADR-022) keep NaN detection in every preset where their group is on.

**Why:** Speed first. The second flag keeps NaN detection working with the fast-math speedups.
**Rejected:** `-ffast-math` alone (NaN checks silently removed); drop `-ffast-math` until a measurement on the reference device (the human chose to keep it; no gain is measured yet).
**Revisit if:** a NaN-input test fails in any preset, or a measurement on the Nokia 5.4 shows no gain. Also: wasm has no code-controlled flush-to-zero mode, so denormal behavior differs from x86 (verify).

## ADR-021: Math conventions: Godot 4.8 names, right-handed, column vectors

**Status:** accepted
**Scope:** global
**Context:** Every module uses the math types. A silent mismatch of handedness, axis or multiplication order puts objects in wrong places without any error. Godot 4.8 is MIT, its names are in the training data of most models, and its conventions match glTF, OpenGL and Jolt, so the stack needs no conversion inside.

**Decision:**
- Right-handed system, Y up, -Z forward for camera and light. Meters and seconds.
- Column vectors. For matrices and quaternions, `a * b` applies `b` first; `q * v` rotates `v`.
- Quaternion xyzw, Hamilton convention. Angles are in radians.
- Names of types, functions and methods follow Godot 4.8 (docs/conventions.md, Names).
- No handedness or up-axis template parameter. Conversions from other tools happen at import.

**Why:** One convention for every module, so examples from Godot translate line by line and no import needs conversion inside the engine.
**Rejected:** left-handed Unity and Unreal conventions (every glTF import and every Jolt call would need conversion); handedness as a template parameter (generic code gets hard, Godot names are lost); strong types Point, Vector, Normal (drift from Godot, longer examples).
**Revisit if:** a target API needs another convention and conversion at the border is no longer enough.

## ADR-022: Check groups and check macros

**Status:** accepted
**Replaces:** the check levels of the previous version of this entry (BOUNDARY, OPERATION, ARF_CHECK_LEVEL)
**Scope:** global
**Context:** Levels put one module's cost decision (math hot paths) on a global switch that every module would inherit. Each level also added two macros. Groups are a finer switch per module, and they can be set per build in CMake.

**Decision:**
- No check levels. Each check belongs to a group, and each group is declared in CMake with `arf_check_group(name)` on the engine target `archforge_engine`. It creates the option `ARF_CHECK_<name>`, default ON, which is passed as a define set to 1 or 0.
- Four macros in check.h: `ARF_CHECK_IN_TO(target, group, cond, ...)`, `ARF_CHECK_TO(target, cond, ...)`, `ARF_CHECK_IN(group, cond, ...)` and `ARF_CHECK(cond, ...)`. The short forms pass `main()` as target. `ARF_CHECK` and `ARF_CHECK_TO` use group ALWAYS, which is always 1.
- A check whose group is 0 yields true and does not evaluate its condition or its target.
- A group name that is not declared is a compile error.
- Checks on hot paths belong to their own group (MATH_HOT). Presets turn that group off in release.
- The macros are ternary expressions, not `if constexpr`, because a check is used inside expressions.
- `ARF_STRIP_MESSAGES` (ADR-009) is unchanged.

**Why:** One switch per group, with no levels in the code. A module is debugged by turning on its own groups. Four macros cover both the target and the group, and a new group adds no macro.
**Rejected:** levels BOUNDARY and OPERATION (a module's cost decision on a global switch, and two more macros per target); one switch for all checks (too coarse); checks always on (cost on mobile); checks only in tests (bugs in play builds leave no log); `if constexpr` (needs a lambda inside an expression, harder to read and debug, same runtime cost).
**Revisit if:** the number of groups grows past about ten, or a group must stay on in release.

## ADR-023: Transform3D stores Basis and origin, as Godot

**Status:** accepted
**Scope:** global
**Context:** Scene state, saves, the renderer's GPU data and physics sync all store transforms. A TRS layout would change saved data and the interpolation rules in scene. Godot 4.8 stores Transform3D as a basis and an origin. The human chose to match Godot exactly wherever the layout reaches storage.

**Decision:**
- Transform3D is a Basis (three columns) and an origin. Scene, saves and GPU upload data use this layout.
- A TRS view (quaternion, scale) is a conversion function, never a storage layout.
- The layout is not a build define.

**Why:** Godot names and layout match, so examples translate directly. No conversion is needed at save or at upload.
**Rejected:** TRS storage (cannot represent skew; differs from Godot); a build define that selects the layout (two saved formats, and scene data would differ between builds).
**Revisit if:** the measured cost of decomposing Basis and origin for interpolation breaks the frame budget on the Nokia 5.4, or a scene needs non-affine transforms.

## ADR-024: Runtime reflection: entt::meta with checked helpers

**Status:** accepted
**Replaces:** ADR-017
**Amended:** 2026-12-14 (attributes in custom data; checked helpers allowed; "no wrapper" withdrawn)
**Scope:** global
**Context:** ADR-017 put our own layer between the modules and entt::meta, with describe<T> for classes with private state. That layer stored values as void* and std::any, its compile errors came from our own templates, and its attribute lookup assumed a closed list of attribute types. The project has no outside users and no compatibility promise (docs/vision.md), so hiding entt buys little.

**Decision:**
- Runtime reflection is entt::meta. Modules and games may call entt directly.
- reflection also provides checked_get, checked_set, checked_call, get_by_path, set_by_path and call_by_path. They are thin functions over entt::meta: no storage and no type erasure of their own. They report failures with check (reflection B7, B21).
- Classes with private state register in their .cpp through the entt::meta factory. describe<T> is not used.
- `reflect` still describes aggregates at compile time.
- Attributes are not entt properties. They are stored as custom data per type, field and attribute, and found by stable id (reflection B17 to B20).

**Why:** Entt's names and compile errors stay available to everyone. The checked helpers give one reporting style for the common paths. Attributes are looked up per field by id, which custom data serves directly. (The implementation chat proposed the custom-data storage; its full reasoning is not recorded here.)
**Rejected:** a wrapper that hides entt and stores values as void* or std::any (our own compile errors, one layer more to test); describe<T> (a second registration path for the same data); attributes as entt properties (replaced by custom data, 2026-12-14).
**Revisit if:** entt::meta cannot express a needed case, or C++26 reflection is available on all three compilers (the revisit condition of ADR-017).

## ADR-025: VFS paths and schemes

**Status:** accepted
**Scope:** global
**Context:** Paths go into scene files, bundle indexes, URLs, shader includes and saves. A path that works on one system and fails on another breaks all of them. macOS stores file names in NFD, other systems use NFC, so one name can open differently.

**Decision:**
- Three schemes: `res://` (game data), `user://` (saves, settings), `cache://` (disposable data; the engine may remove it when quota is short).
- `res://` segments: ASCII letters, digits, `_`, `-`, `.`. Game data paths are fixed in bundle indexes and URLs, where case and encoding differ by system.
- `user://` and `cache://` segments: letters, marks, decimal digits, `_`, `-`, `.`, space. Stored and compared in NFC. No emoji and no symbols.
- Case-sensitive in every scheme. No `.`, `..`, empty segments, `\`, NUL or control characters.
- A path from data that breaks the grammar gives `InvalidPath`. A path written in code that breaks it fails `check`.

**Why:** ASCII game data keeps bundles and URLs identical on every system. Unicode saves let players name files in their language. NFC makes macOS and other systems agree.
**Rejected:** ASCII everywhere (saves cannot use the player's language); Unicode in `res://` (bundle indexes and URLs would differ by system and normalization); case folding (Windows and web URLs differ, and folding changes names silently); OS-native paths (break on web).
**Revisit if:** a platform compares names in a way NFC does not cover, or players need symbols in save names.

## ADR-026: VFS access rules: read-only game data, atomic whole-buffer writes

**Status:** accepted
**Scope:** global
**Context:** Saves and configs are small now. Gigabyte files and streamed edits may come later. Browsers cannot change a stored file in place, only replace it in one transaction.

**Decision:**
- `res://` is read-only in the game and read-write in the editor. The app sets this mode at startup.
- `write_bytes` replaces the whole file. A reader sees the old or the new content, never a mix. On web it is one IndexedDB transaction; on desktop it writes a temporary file and renames it over the target.
- Streaming writes are not offered now. They are added later as a new call; existing callers do not change.
- `cache://` content may vanish at any time. Callers handle `NotFound`.

**Why:** Whole-buffer atomic writes work the same on every backend, and a closed tab cannot leave a half-written save. The editor needs to write sources, as Godot tool scripts do, so it needs read-write `res://`.
**Rejected:** writable handles on all schemes (browsers do not map them, and a closed tab leaves half-written files); read-only `res://` in the editor (the editor could not write its sources).
**Revisit if:** a real save or asset cannot be written in one buffer, which makes streaming writes necessary.

## ADR-027: Asset format versions and migration chain (editor only)

**Status:** accepted
**Scope:** global
**Context:** Custom asset formats of a game change often before its first release, and seldom after. The engine's own formats change rarely. The game executable and its assets ship together, so the game does not migrate assets. The editor must open assets of any earlier version, as Godot does.

**Decision:**
- Each asset file root holds an integer version of the asset category (serialization, file root).
- The game refuses an asset whose version differs from its build (SerError VersionMismatch). The game has no migration code.
- The editor holds the migration chain: one step per version, each converting version N to N+1. This code exists in debug and release editor builds only.
- Opening an older asset applies the steps in memory. The disk changes only when the user saves. The first save of an old asset asks for one confirmation (default).
- Each step has a test on a saved sample of its version.
- The editor never runs git. It writes files; commits are made by the human.

**Why:** The game carries no migration code for files that never reach it. The chain grows slowly after release, and each step is short and tested.
**Rejected:** one converter build per old version (the user must know which editor opens which asset); migrations in the game (code and tests in every shipped build for files that never exist there).
**Revisit if:** the chain grows past about 50 steps, or a change cannot be written as a step over the file root data.

## ADR-028: 32-bit stable ids (replaces ADR-019)

**Status:** accepted
**Scope:** global
**Context:** Stable ids are the CBOR keys of fields and the tags of polymorphic values. JSON carries names, not ids. A 64-bit id is safe in CBOR, but readers of JSON may lose integers above 2^53, so a 64-bit id would need special handling in two formats. At 32 bits, the chance of at least one collision is about 0.01% for 10^3 names and about 1% for 10^4. The project has a few thousand names, and a collision is found at registration in dev builds.

**Decision:**
- `hashed_string::hash_type` is 32 bits (entt default). No build define changes it.
- Stable ids in CBOR keys and in type tags are 32 bits.
- A collision among registered names is a check failure at registration in dev builds (reflection B14, B20).
- Stable id tests use a golden table of known values.

**Why:** Half the size of the CBOR key, and one width for every format. The human accepted the collision risk, which dev builds catch.
**Rejected:** 64 bits everywhere (JSON readers may lose the value above 2^53); 64 bits in CBOR only (two widths for one concept).
**Revisit if:** a collision appears in release, or the registry grows past about 10^4 names.

## ADR-029: Entity references in files: NodePath

**Status:** accepted
**Scope:** global
**Context:** entt::entity values are valid only in one run of one process. Scene files, prefabs, saves, editor selection and undo must name entities in a way that survives a reload, a prefab instance and a delete and restore. The human wants no string ids but accepts what Godot does: the editor experience of Godot is the reference.

**Decision:**
- A reference to an entity in a file or in the editor is a NodePath: the names of entities from the scene root, relative (with `..`) or absolute. Sibling names are unique (ecs B11).
- Runtime code holds entt::entity. A path becomes an entity when the scene loads. Hot code uses no strings.
- Renaming or moving an entity changes its path. The editor repairs references inside the same scene; references from other assets are reported.
- editor_state keeps paths, not entity values, for undo of a destroyed and restored entity.
- Ids that are valid across processes (MMO, server sync) are not decided here (Q-023).

**Why:** One mechanism that people already know from Godot, and no id registry to keep unique across branches and prefab instances.
**Rejected:** a random 32-bit id per entity in a scene file (paths through nested prefabs need two numbers, more machinery than the human wants now); a global random 52-bit id (two instances of one prefab need derived ids, collisions cannot be checked at creation); a counter in the file (two git branches take the same next number).
**Revisit if:** repairing references on rename costs more than it saves, or MMO sync needs ids stable across processes.

## ADR-030: Colour pipeline: linear 3D, gamma UI, encode at composition

**Status:** accepted
**Scope:** global
**Context:** Lighting needs linear maths. The browser blends UI in sRGB values, and the RmlUI prototype is checked against the browser, so UI blended in linear space would not match it. Desktop swapchains can be sRGB. The WebGL2 default framebuffer is not sRGB (verify).

**Decision:**
- The 3D pass writes linear values to a linear HDR target.
- UI is drawn into a separate gamma-space target in a non-sRGB format. UI textures are sampled without sRGB decoding.
- One composition pass per frame, owned by renderer, encodes the 3D target to sRGB, blends UI premultiplied in gamma values, and writes the swapchain.
- An sRGB swapchain receives linear values, so hardware encoding returns the gamma value (within one 8-bit step, verify). A non-sRGB swapchain receives the gamma value directly.
- No tone mapping in v1.

**Why:** Lit meshes keep their saturated colour, and UI matches the browser preview to within one 8-bit step. One composition point holds the rule.
**Rejected:** linear UI on an sRGB swapchain (UI edges and alpha differ from the browser); gamma for everything (wrong lighting); tone mapping in v1 (changes lit colours that must stay as authored).
**Revisit if:** the composition pass exceeds the frame budget on Nokia 5.4; the device lacks float colour targets and the fallback is too lossy; a browser comparison fails the threshold in config.

## ADR-031: Sources of truth: game data stays in ECS, scene and resources

**Status:** accepted
**Scope:** global
**Context:** An observable wrapper can hold game data. Then the same fact lives twice, in the source and in the wrapper, and the two copies must be kept in sync. A missed update shows stale data without any error. The UI reads much data that changes every frame, and a wrapper on each field would cost memory and time in components that the UI never reads.

**Decision:**
- Game data (simulated or saved) lives in ECS components, scene nodes and resources. observables holds only UI-only state and values derived from those sources.
- The UI shows game data through bindings (ui_rml) that read the source: sampled every frame, or updated by a change event from the source.
- No component field is an observable. Attributes (ADR-016) stay on plain fields.

**Why:** One copy of each fact. Wrappers stay where they pay off: derived values with several readers, and UI-only state.
**Rejected:** observables as the model store (two copies to keep in sync); observable fields inside components (memory for fields no UI reads, and it breaks plain struct serialization of ADR-016); a reflection proxy that wraps all writes (hidden writes, hard to debug).
**Revisit if:** a game needs many views of saved state that sampling cannot serve in time, or the ECS write path (Q-025) cannot report changes.
