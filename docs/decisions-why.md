# Decisions: reasons and rejected options

Reasons of global decisions. One section per ADR, the same ID as in docs/decisions.md.
This file never holds rule text: the rules are in decisions.md. Not in agent packs (docs/README.md, "Context for agents").
Superseded ADRs keep one line: the reason of the supersede.

## ADR-003: Ownership and smart pointers
**Status:** recommendation
**Amended:** 2026-12-27 (loaded resources are owned by their slot and counted by ResourceRef; ADR-039)
**Context:** Many modules share objects. Asset loading is asynchronous, so a load can finish after its owner is gone.
**Why:** Standard types need no extra code and are known to agents and the human. Resources are a special case: their content is replaced on hot reload, so one slot owns it and holders keep a reference to the slot.
**Rejected:** own or intrusive smart pointer (only useful if shared_ptr proves too slow).
**Revisit if:** profiling shows shared_ptr is a cost.

## ADR-004: Default containers
**Status:** accepted
**Context:** std::map and std::unordered_map allocate per node and are slow. Games mostly look up and iterate.
**Why:** Lookup and iteration dominate; flat tables are compact and fast. std::flat_map is C++23, so C++20 needs a library.
**Rejected:** STL containers only (slow maps); ankerl::unordered_dense (one more library).
**Revisit if:** the wasm size or build time of the Boost parts breaks the budget.

## ADR-005: Error handling
**Status:** superseded by ADR-009
**Reason of supersede:** a check that traps in release loses the state and the place of the failure.

## ADR-006: Namespaces
**Status:** accepted
**Amended:** 2026-11-26 (rule for types and free functions)
**Context:** Names of all modules must not clash. Some modules keep process-wide state behind free functions (ADR-007).
**Why:** Types keep short names. Functions that touch module state read better with the module name. Tests are not affected: fakes are plugged in by interfaces or by the module's setter (ADR-007).
**Rejected:** a namespace per module (longer code, awkward aliases from common); a module prefix in class names (ugly, no gain over one namespace).
**Revisit if:** name clashes between modules appear.

## ADR-007: Global state: free functions, no singletons
**Status:** accepted
**Amended:** 2026-12-23 (a module may depart from the default with a stated, confirmed reason; singleton classes stay forbidden)
**Context:** Loggers, time and the platform exist once per process. Godot-style singletons and global state hidden in functions are the two usual ways. Tests must replace them with fakes. The first text forbade any departure. The GUI needs one: its store is found from the render pass, not passed to every component, whose signature is fixed (`Node name(args...)`). A preview of GUI components in the editor needs a second GUI state in the same process, which a scope gives without changing component signatures.
**Why:** Same global state, less code, no pretence of an object. Classes stay for what can be multiplied. Passing by reference stays the default because it keeps every dependency visible in the signature. The departure exists for state that is a context of a pass rather than data: it is visible in one place (the scope), and components keep their signatures. Requiring a stated reason and the human's confirmation keeps departures rare and readable.
**Rejected:** a rule with no departure (forces a context parameter into every component, or a second process for an editor preview); a departure that needs no written reason (hidden state, the reason of this rule is lost); singleton classes (an extra layer; no scripting needs them, and this stays forbidden).
**Revisit if:** departures appear in more than two modules, or a bug caused by a scope used outside its pass is found more than once.

## ADR-009: Error handling: check never traps
**Status:** accepted
**Replaces:** ADR-005
**Context:** The editor is planned. A contract violation must reach the log where the developer sees it, without losing scene state, in every build.
**Why:** A crash in release hides where and in what state the code failed. A log entry keeps the state and shows the place in the editor log.
**Rejected:** trap in release (ADR-005: loses the state and the place of failure); exceptions (wasm cost, verify; unsafe in per-frame code).
**Revisit if:** violations are repeatedly missed because nobody reads the log, or a needed library cannot be built without exceptions (verify).

## ADR-010: Test framework: doctest
**Status:** accepted
**Context:** Module docs describe tests in "Test strategy", but no framework was chosen. Tests are written by agents from module docs and headers, so one framework must be known to all of them.
**Why:** Chosen by the human, already connected with a test that runs. Header-only and light to compile (verify).
**Rejected:** Catch2, GoogleTest (reason not recorded; add one if known).
**Revisit if:** doctest does not build with -fno-exceptions on the pinned compilers, or test compile time becomes a bottleneck.

## ADR-012: Fixed-width integer types in arf
**Status:** accepted
**Context:** Code states the width of integers (resource ids, file formats, handles). The std:: spellings are long and would repeat in every file. Documents and agents tend to write the std:: spellings unless the names are fixed in one place.
**Why:** Shorter code, and one header controls the set. Using-declarations keep the std types, so there are no new types and no conversions. One spelling in every document keeps agents from drifting to std::.
**Rejected:** own integer typedefs (a second set of names for the same types); std:: spelling everywhere (verbose).
**Revisit if:** a platform needs a type that std does not provide.

## ADR-013: Input through SDL3 on all platforms
**Status:** accepted
**Closes:** Q-013; Q-015 (option B: desktop pumps SDL events in on_turn_begin, web makes no pump call)
**Scope:** global
**Context:** On web, one DOM input event reached both SDL and the emscripten input callbacks on the same canvas. Counts differed: 205 duplicate matches and 195 events seen by one side only on desktop Chrome; 0 matches and 400 on one side only on Android Chrome (spike, 2026-12-02). SDL3 fullscreen returned true on Android Chrome in a touch (F5).
**Why:** One source of input on every platform, so no duplicate or missing events from two paths. The GUI keeps working during a pause, while the game waits.
**Rejected:** B, SDL on desktop and emscripten input on web: two paths on one canvas, and the counts did not match in the spike. C, SDL on desktop and emscripten fullscreen and mouse modes on web: in one frame the emscripten request failed after SDL had entered fullscreen (F4).
**Revisit if:** SDL3 input misses events on a target browser, or the emscripten SDL3 port changes its event path.

## ADR-014: Diligent Engine for rendering on web and desktop
**Status:** accepted
**Closes:** Q-002 (Q-003 removed: its fallback is not needed)
**Amended:** 2026-12-17 (where M2 and M3 are measured; desktop backend)
**Scope:** global
**Context:** Browser rendering needs a WebGL2 backend, and the renderer library affects every graphics module. A spike built Diligent with emscripten and drew a colored triangle and a textured quad in the browser (2026-12-03/04). Debug build, against an SDL-only build: wasm +151 KB raw, +49 KB brotli, about 0.5% of the 10 MB Good download budget. Release sizes, sizes with real assets and time to first frame on the Nokia 5.4 are not measured.
**Why:** It builds and draws in the browser, and its size cost is small against the budget in the debug build. A minimal example gives the numbers early.
**Rejected:** own GLES renderer (Q-003): a second backend to write, test and maintain, needed only if Diligent fails M2 or M3; measuring on a released game (circular: the game needs the renderer).
**Revisit if:** M2 or M3 fails on release and on the device, or re-applying the fork patches on each update costs more than it saves.

## ADR-015: Shader source language: HLSL, compiled by DXC
**Status:** accepted
**Closes:** Q-016
**Amended:** 2026-12-25 (compilers only in the editor and the cooker; one payload per target; desktop payload is GLSL 330 core)
**Scope:** global
**Context:** Diligent takes HLSL for D3D and Vulkan. The emscripten build has no HLSL to GLSL translator (spike). Diligent ships an offline converter (HLSL2GLSLConverterLib, readme dated 2015 to 2018, no macro expansion, no implicit conversions) and DXC, glslang and SPIRV-Cross used by its own build. The browser cannot compile shaders.
**Why:** One source and one compiler for all targets. DXC expands macros, which generated shader variants need. The converter's readme limits (no macros, no implicit conversions) and its age make it the weaker path.
**Amendment reason (2026-12-25):** A game ships only compiled payloads, so no game build grows by a compiler and no player sees a shader compile error. Desktop OpenGL gets its own payload from the same HLSL, in the desktop GLSL profile (330 core), and web keeps GLSL ES 300. The source stays one; only the payloads differ per target.
**Rejected in amendment:** DXC and SPIRV-Cross in game builds (size, compile errors visible to the player, a second compile path to test); one GLSL ES payload for desktop too (desktop GL uses its desktop profile, and ES on desktop is not what we test).
**Rejected:** HLSL2GLSLConverterLib (no macro expansion, strict GLES typing, readme 2015 to 2018); GLSL 4.50 as source (a second source language, and D3D still needs a translation); GLSL ES as the only source (web-only, D3D needs a translation later).
**Revisit if:** SPIRV-Cross output fails the WebGL2 compile for our shaders, DXC cannot emit SPIR-V for a feature we need, or a game must compile shaders at run time (for example user-authored shaders).

## ADR-016: Annotated fields: attributes beside the field
**Status:** accepted
**Closes:** Q-018 (part: field attributes). The number was never written to open-questions.md; it is kept here for the record.
**Scope:** global
**Context:** Attributes of a field (range, unit, category, flags) must stay next to the field, so that a reader sees them where the field is declared. C++20 cannot read `[[...]]` attributes, so they cannot carry this data. Attributes written as static members after the field repeat the field name and need a macro. Spike `reflection_stack` (2026-12-11/12): `sizeof(annotated<float, ...>)` equals `sizeof(float)` with 0, 1 and 3 attributes and with a fixed_string attribute; `reflect` reports the field type as `annotated`, not unwrapped.
**Why:** Attributes sit at the field, and reads and writes of the field do not change.
**Rejected:** static member after the field (repeats the name, needs a macro); attribute macro (C++20 cannot read it); attributes only in a separate list (hard to see which field they belong to). A separate list stays for types we do not own.
**Revisit if:** C++26 `[[=...]]` annotations (P3394) are available on all three compilers and reflect reads them.

## ADR-017: Reflection stack
**Status:** superseded by ADR-024
**Reason of supersede:** our own layer hid entt::meta, stored values as void* and std::any, produced compile errors from our own templates, and used a closed list of attribute types. The project has no outside users (docs/vision.md), so hiding entt buys little.

## ADR-018: Accessors: plain overloads
**Status:** accepted
**Closes:** Q-012
**Scope:** global
**Context:** A property proxy would allow `obj.x() = value`, but it changes the type of every member that uses it and adds a second wrapper style next to `annotated` (ADR-016).
**Why:** Plain overloads are easy for humans and agents, and they do not change member types.
**Rejected:** `property<Getter, Setter>` proxy (changes member types seen by `reflect` and generic code).
**Revisit if:** a second case appears that plain overloads cannot express.

## ADR-019: Stable ids are 64-bit
**Status:** superseded by ADR-028
**Reason of supersede:** JSON cannot carry 64-bit ids exactly in every reader, and the collision risk at 32 bits was accepted.

## ADR-020: Floating-point flags: fast-math with NaN detection kept
**Status:** accepted
**Scope:** global
**Context:** The main target is the mobile browser, where speed is the first limit. `-ffast-math` implies `-ffinite-math-only`, which lets the compiler assume no NaN exists and fold `isnan` to false. Then the NaN checks of ADR-022 silently do nothing. No measurement of the gain exists yet.
**Amended:** 2027-01-02 (basisu's targets are built without -ffast-math and with -ffp-contract=off: upstream forbids fast-math for its transcoder, and its output must match across builds. Our own code keeps the rule.)
**Why:** Speed first. The second flag keeps NaN detection working with the fast-math speedups.
**Rejected:** `-ffast-math` alone (NaN checks silently removed); drop `-ffast-math` until a measurement on the reference device (the human chose to keep it; no gain is measured yet).
**Revisit if:** a NaN-input test fails in any preset, or a measurement on the Nokia 5.4 shows no gain. Also: wasm has no code-controlled flush-to-zero mode, so denormal behavior differs from x86 (verify).

## ADR-021: Math conventions: Godot 4.8 names, right-handed, column vectors
**Status:** accepted
**Scope:** global
**Context:** Every module uses the math types. A silent mismatch of handedness, axis or multiplication order puts objects in wrong places without any error. Godot 4.8 is MIT, its names are in the training data of most models, and its conventions match glTF, OpenGL and Jolt, so the stack needs no conversion inside.
**Why:** One convention for every module, so examples from Godot translate line by line and no import needs conversion inside the engine.
**Rejected:** left-handed Unity and Unreal conventions (every glTF import and every Jolt call would need conversion); handedness as a template parameter (generic code gets hard, Godot names are lost); strong types Point, Vector, Normal (drift from Godot, longer examples).
**Revisit if:** a target API needs another convention and conversion at the border is no longer enough.

## ADR-022: Check groups and check macros
**Status:** accepted
**Replaces:** the check levels of an earlier version of this entry (BOUNDARY, OPERATION, ARF_CHECK_LEVEL)
**Scope:** global
**Context:** Levels put one module's cost decision (math hot paths) on a global switch that every module would inherit. Each level also added two macros. Groups are a finer switch per module, and they can be set per build in CMake.
**Why:** One switch per group, with no levels in the code. A module is debugged by turning on its own groups. Four macros cover both the target and the group, and a new group adds no macro.
**Rejected:** levels BOUNDARY and OPERATION (a module's cost decision on a global switch, and two more macros per target); one switch for all checks (too coarse); checks always on (cost on mobile); checks only in tests (bugs in play builds leave no log); `if constexpr` (needs a lambda inside an expression, harder to read and debug, same runtime cost).
**Revisit if:** the number of groups grows past about ten, or a group must stay on in release.

## ADR-023: Transform3D stores Basis and origin, as Godot
**Status:** accepted
**Scope:** global
**Context:** Scene state, saves, the renderer's GPU data and physics sync all store transforms. A TRS layout would change saved data and the interpolation rules in scene. Godot 4.8 stores Transform3D as a basis and an origin. The human chose to match Godot exactly wherever the layout reaches storage.
**Why:** Godot names and layout match, so examples translate directly. No conversion is needed at save or at upload.
**Rejected:** TRS storage (cannot represent skew; differs from Godot); a build define that selects the layout (two saved formats, and scene data would differ between builds).
**Revisit if:** the measured cost of decomposing Basis and origin for interpolation breaks the frame budget on the Nokia 5.4, or a scene needs non-affine transforms.

## ADR-024: Runtime reflection: entt::meta with checked helpers
**Status:** accepted
**Replaces:** ADR-017
**Amended:** 2026-12-14 (attributes in custom data; checked helpers allowed; "no wrapper" withdrawn)
**Scope:** global
**Context:** ADR-017 put our own layer between the modules and entt::meta, with describe<T> for classes with private state. That layer stored values as void* and std::any, its compile errors came from our own templates, and its attribute lookup assumed a closed list of attribute types. The project has no outside users and no compatibility promise (docs/vision.md), so hiding entt buys little.
**Why:** Entt's names and compile errors stay available to everyone. The checked helpers give one reporting style for the common paths. Attributes are looked up per field by id, which custom data serves directly. The implementation chat proposed the custom-data storage; its full reasoning is not recorded here.
**Rejected:** a wrapper that hides entt and stores values as void* or std::any (our own compile errors, one layer more to test); describe<T> (a second registration path for the same data); attributes as entt properties (replaced by custom data, 2026-12-14).
**Revisit if:** entt::meta cannot express a needed case, or C++26 reflection is available on all three compilers (the revisit condition of ADR-017).

## ADR-025: VFS paths and schemes
**Status:** accepted
**Amended:** 2026-12-26 (`remote://` added for web chunks; read-only; four schemes)
**Scope:** global
**Context:** Paths go into scene files, bundle indexes, URLs, shader includes and saves. A path that works on one system and fails on another breaks all of them. macOS stores file names in NFD, other systems use NFC, so one name can open differently.
**Why:** ASCII game data keeps bundles and URLs identical on every system. Unicode saves let players name files in their language. NFC makes macOS and other systems agree.
**Amendment reason (2026-12-26):** The CDN for web serves brotli or gzip, but not Range requests or CORS. Chunks must come from the page's origin, and bundles must not know the network. A scheme hides where bytes come from: bundles reads `remote://` through vfs, and the fetch function never appears in a public API.
**Rejected in amendment:** a fourth scheme named `cdn://` (it names an origin that may differ per portal); a fetch function in vfs's public API (exposes where a file comes from); query strings for cache busting (some portals strip them); chunks on another origin (not supported).
**Rejected:** ASCII everywhere (saves cannot use the player's language); Unicode in `res://` (bundle indexes and URLs would differ by system and normalization); case folding (Windows and web URLs differ, and folding changes names silently); OS-native paths (break on web).
**Revisit if:** a platform compares names in a way NFC does not cover, or players need symbols in save names.

## ADR-026: VFS access rules: read-only game data, atomic whole-buffer writes
**Status:** accepted
**Scope:** global
**Context:** Saves and configs are small now. Gigabyte files and streamed edits may come later. Browsers cannot change a stored file in place, only replace it in one transaction.
**Why:** Whole-buffer atomic writes work the same on every backend, and a closed tab cannot leave a half-written save. The editor needs to write sources, as Godot tool scripts do, so it needs read-write `res://`.
**Rejected:** writable handles on all schemes (browsers do not map them, and a closed tab leaves half-written files); read-only `res://` in the editor (the editor could not write its sources).
**Revisit if:** a real save or asset cannot be written in one buffer, which makes streaming writes necessary.

## ADR-027: Asset format versions per type; migration chain (editor only)
**Status:** accepted
**Amended:** 2026-12-27 (one version per Resource type, not per file root; ADR-037)
**Scope:** global
**Context:** Custom asset formats of a game change often before its first release, and seldom after. The engine's own formats change rarely. The game executable and its assets ship together, so the game does not migrate assets. The editor must open assets of any earlier version, as Godot does. Since ADR-037 the set of saved types is open. One version for the whole file would bump every file on any change to any type.
**Why:** A version per type lets one type migrate without touching the others. Small changes need no version: unknown fields are skipped and missing ones take their defaults (serialization B6, B7). The game carries no migration code for files that never reach it, and the chain grows slowly after release, one short tested step at a time.
**Rejected:** one version per project (any change bumps every file); one converter build per old version (the user must know which editor opens which asset); migrations in the game (code and tests in every shipped build for files that never exist there); no version (silent misreads).
**Revisit if:** the chain grows past about 50 steps for one type, or a change cannot be written as a step over the fields of one type.

## ADR-028: 32-bit stable ids (replaces ADR-019)
**Status:** accepted
**Scope:** global
**Context:** Stable ids are the CBOR keys of fields and the tags of polymorphic values. JSON carries names, not ids. A 64-bit id is safe in CBOR, but readers of JSON may lose integers above 2^53, so a 64-bit id would need special handling in two formats. At 32 bits, the chance of at least one collision is about 0.01% for 10^3 names and about 1% for 10^4. The project has a few thousand names, and a collision is found at registration in dev builds.
**Why:** Half the size of the CBOR key, and one width for every format. The human accepted the collision risk, which dev builds catch.
**Rejected:** 64 bits everywhere (JSON readers may lose the value above 2^53); 64 bits in CBOR only (two widths for one concept).
**Revisit if:** a collision appears in release, or the registry grows past about 10^4 names.

## ADR-029: Entity references in files: NodePath
**Status:** accepted
**Amended:** 2026-12-30 (repair in open scenes; unresolved paths are kept)
**Scope:** global
**Context:** entt::entity values are valid only in one run of one process. Scene files, prefabs, saves, editor selection and undo must name entities in a way that survives a reload, a prefab instance and a delete and restore. The human wants no string ids but accepts what Godot does: the editor experience of Godot is the reference.
**Why:** One mechanism that people already know from Godot, and no id registry to keep unique across branches and prefab instances.
**Amendment reason (2026-12-30):** Instance overrides are keyed by path, so a rename in a base scene affects other scenes. Repairing open scenes is cheap. Keeping unresolved data means a closed scene loses nothing and can be fixed later. Rejected: repair in every scene of the project (needs a project index of instances); local integer ids per entity (a second reference mechanism with many special cases).
**Rejected:** a random 32-bit id per entity in a scene file (paths through nested prefabs need two numbers, more machinery than the human wants now); a global random 52-bit id (two instances of one prefab need derived ids, and collisions cannot be checked at creation); a counter in the file (two git branches take the same next number).
**Revisit if:** repairing references on rename costs more than it saves, or MMO sync needs ids stable across processes.

## ADR-030: Colour pipeline: linear HDR 3D, tone mapping, gamma UI
**Status:** accepted
**Amended:** 2026-12-24 (UI draws onto the output after composition, with no separate gamma target; the output target is non-sRGB; the encode happens in the composition shader)
**Amended:** 2026-12-25 (tone mapping and bloom are in v1; the 3D target is linear HDR; exposure is applied before the curve)
**Scope:** global
**Context:** Lighting needs linear maths. The browser blends UI in sRGB values, and the RmlUI prototype is checked against the browser, so UI blended in linear space would not match it. Desktop swapchains can be sRGB. The WebGL2 default framebuffer is not sRGB (verify). Physical light values (ADR-034) go far above 1.
**Why:** Lit meshes keep their saturated colour, and UI matches the browser preview. One composition point holds the rule. A tone curve maps physical HDR values into the displayable range without clipping them to flat white.
**Amendment reason (2026-12-24):** The UI pass is the last pass and needs no blend with the 3D image. A separate gamma target and a blend at composition cost one output-sized target and a copy each frame. Layers are non-sRGB gamma targets anyway, so the output and layer formats match. Encoding in the shader removes the branch for an sRGB swapchain, whose hardware behaviour is still verify.
**Amendment reason (2026-12-25):** Physical light (ADR-034) exceeds 1 after exposure in bright areas. Without a curve these values clip to flat white. The Khronos PBR Neutral curve keeps the hue of the base colour and leaves mid-tones nearly unchanged, so authored colours stay recognisable. Bloom needs the HDR values, so it runs before the curve. The human required tone mapping and bloom in v1.
**Rejected:** linear UI on an sRGB swapchain (UI edges and alpha differ from the browser); gamma for everything (wrong lighting); tone mapping in v1 (the first version, changes lit colours that must stay as authored; superseded by the 2026-12-25 amendment).
**Rejected in amendment (2026-12-24):** keeping the separate gamma target (one more output-sized target and a blit, against the memory goal of the UI pass); hardware sRGB encoding on the output (needs an sRGB swapchain, and the web canvas format is verify).
**Rejected in amendment (2026-12-25):** ACES (shifts hues and desaturates highlights; a stylized game may choose it later as a strategic setting); Reinhard (washes out highlights); no curve (clips light above 1).
**Revisit if:** the composition pass exceeds the frame budget on Nokia 5.4; the device lacks float colour targets and the fallback is too lossy; a browser comparison fails the threshold in config; UI needs to blend in linear space for a visual requirement; a stylized game needs ACES (then the operator becomes a strategic setting, ADR-033); one exposure value cannot serve interiors and exteriors (automatic exposure).

## ADR-031: Sources of truth: game data stays in ECS, scene and resources
**Status:** accepted
**Scope:** global
**Context:** An observable wrapper can hold game data. Then the same fact lives twice, in the source and in the wrapper, and the two copies must be kept in sync. A missed update shows stale data without any error. The UI reads much data that changes every frame, and a wrapper on each field would cost memory and time in components that the UI never reads.
**Why:** One copy of each fact. Wrappers stay where they pay off: derived values with several readers, and UI-only state.
**Rejected:** observables as the model store (two copies to keep in sync); observable fields inside components (memory for fields no UI reads, and it breaks plain struct serialization of ADR-016); a reflection proxy that wraps all writes (hidden writes, hard to debug).
**Revisit if:** a game needs many views of saved state that sampling cannot serve in time, or the ECS write path (Q-025) cannot report changes.

## ADR-032: File formats belong to the module that reads them
**Status:** accepted
**Amended:** 2026-12-26 (a Resource type's file format is the generic one of ADR-037; other formats keep the reader's rule)
**Scope:** global
**Context:** Several modules write files: the cooker, the editor, scene and save files, the gui pack manifest, the user settings. A writer that declares its own structure can drift from the reader, and the error shows only when a file fails to load.
**Why:** One definition per format. The reader already has to parse the format, so it is the natural owner. Writers reuse the reader's types, and a format change is made in one module. This is the same rule as ADR-031 applied to files.
**Amendment reason (2026-12-26):** Resource types (ADR-037) are saved by the engine, so they have one generic file format and no module declares it. Cooked binary formats (ShaderPackage, resource_formats) need alignment and no pointers, which the JSON and CBOR path does not give, so their readers keep the rule above.
**Rejected:** the writer owns the format (two copies of the structure, which ADR-031 forbids for facts); a shared schema file read by all modules (an extra tool and a second source); a generic format for binary cooked data (JSON and CBOR cannot give alignment without pointers).
**Revisit if:** a format gets several readers of equal standing; then it gets its own module.

## ADR-033: Render settings are strategic or numeric
**Status:** accepted
**Scope:** global
**Context:** Some settings change which code runs: shadows on or off, bloom on or off, a quality tier. Others change only numbers: sizes, counts, distances, intensities. Branching on a setting inside a shader costs time on mobile GPUs. Rebuilding everything for a slider wastes the player's time.
**Why:** Each class has one cost model. Numbers pass as values, so no shader branches on a setting. Code changes take one rebuild path, which the profiler can show.
**Rejected:** every setting as a shader value (branches in shaders on every draw, costly on the mobile browser); every setting as a rebuild (a slider change stalls the game).
**Revisit if:** a setting needs both effects, or the rebuild path costs more than a frame on the reference device.

## ADR-034: Light units and exposure
**Status:** accepted
**Scope:** global
**Context:** Light values in a game must mean the same thing in every game on this engine. Bulbs and lamps are rated in lumens. Without physical units each game retunes every light. Physical values for sunlight are about 100 000 lux, far above 1, so the HDR chain needs an exposure scale.
**Why:** Authored values match real ratings. The conversion is one division per light on the CPU, and the shader cost is the same as with abstract intensity. The exposure scale is the single control that makes both sunlight and a lamp visible.
**Cost:** one exposure value cannot serve a bright exterior and a dark interior. Games set exposure per scene at first; automatic exposure comes later.
**Rejected:** abstract intensity (no shared meaning between games, every game retunes); candela for all lights (bulbs are rated in lumens); exposure per light (a light has no exposure of its own).
**Revisit if:** games need automatic exposure in v1, or the 1/d² model is replaced by a model that needs other units.

## ADR-035: Textures are cooked per target; no runtime transcoding
**Status:** accepted
**Closes:** Q-006 (texture part; the format of resource_formats), Q-033 (weak devices: placeholder, no fallback format), Q-034 (procedural textures in v1)
**Amended:** 2026-12-31 (web part moved to ADR-042; native payloads are BC7, BC5 and BC4, encoded with basisu)
**Scope:** global
**Context:** WebGL2 scans of 2026-12-26: Adreno 610 (Nokia 5.4, Chrome 156) has ETC2 and ASTC, no S3TC, no BC. RX 6600 XT (Chrome 156) and Steam Deck (Chrome 157) have ETC2, ASTC, S3TC and BC. The human reports that open-source Radeon drivers may report ASTC and then emulate it through compute shaders; this is not measured. No iOS device is available; iOS is assumed to match Android. A runtime transcoder (KTX2 with BasisU) costs CPU on every load on Snapdragon 662 and adds a library to the web binary (size not measured).
**Why:** The target of a build is known when cook runs, so one payload per target needs no transcoder at run time. This applies the rule of ADR-015 to textures: the game compiles nothing and gets only the payload its device can read. Web gets ASTC, with ETC2 for devices without ASTC; desktop gets BC7 for colour and ORM, and BC5 for normals (BC3 with the DXT5nm layout on desktop browsers, where BC5 is absent). ASTC is not used on desktop even when the driver reports it. The desktop choice assumes Windows as the v1 target, as the human asked; Linux is checked later.
**Rejected:** KTX2 with BasisU (CPU transcode on every load, a new library, lower quality for ETC1S); ETC2 only (desktop Radeon may emulate it, and BC is still needed); RGBA8 everywhere (four times the memory and download); ASTC on desktop (emulated on Radeon, unmeasured); a fallback RGBA8 payload for weak devices (the human decided these devices are not supported).
**Revisit if:** a real device with none of the listed payloads turns up; the number of targets exceeds about six; a native ASTC path on Radeon is measured as real and fast; BC7 cook time becomes a blocker for the editor's round trip.

## ADR-036: Resource identity, names and targets
**Status:** accepted
**Closes:** Q-035 (2026-12-28; the chunk grouping rule is in decisions.md)
**Amended:** 2026-12-27 (renamed from AssetId to ResourceId; the id moves to the root of Resource files; `.meta` holds ids of binary sources only; the name is the path from the project root; the dev index is in `.cache/`)
**Amended:** 2026-12-31 (chunk membership moved to bundles.md; targets are native and web, ADR-042)
**Context:** Godot keeps a `.import` file beside each binary source and a uid in each text resource. Unity keeps a `.meta` file with a GUID for every asset. Both let a file move or be renamed without breaking references. A path stored in data breaks on rename. A cooked name built from the source name would map `level1.scn` and `level1.res` to one name, and it would multiply names once per target.
**Why:** The id is the identity; the path is the readable name. Data holds ids, not paths, so a rename changes only the place of the file. A Resource file holds its id in its root, so the id moves with the file. A binary source has no place for an id inside its bytes, so its id lives in a `.meta` beside it. A copied Resource file keeps its id, and the cook finds the duplicate as it finds two sources with one id. Cooked files carry only the id, so the target sits in the chunk path, not in the asset's name. Two Resource files with one base name are a cook error, so no second resource of the same thing appears silently.
**Amendment reason (2026-12-28):** A chunk holds what one scene reads, so a level's download is one chunk and no resource is copied. The rule reads only data the cooker already has (scene and Resource files), so it needs no test run; there is no test scene before the editor. The start list covers what the references do not show (paths in code). Rejected in amendment: a hand list for all resources (it drifts, and no agent can keep it right); a load log from a test run (a run before every build, and the log must be deterministic); one shared chunk for all multi-scene resources (the start chunk grows with every scene). Revisit if: the number of chunks makes requests too many (then scene sets are merged), or the start chunk exceeds its budget (constraints.md).
**Rejected:** the path as identity (rename breaks every reference); a content hash as identity (every edit changes the id and breaks references); the extension in the cooked name (two files for one thing); one chunk set for all targets (chunks are cooked per target, as the rule says); a `.meta` for Resource files too (one more file to keep in step, and a copied Resource file would not carry its id with it).
**Revisit if:** the grouping rule of this entry changes; a project must keep its ids when copied into another project; 52 bits prove too few for one project (about 4.5 × 10^15 ids; not a risk now); copies of Resource files with duplicate ids are missed by the cook in practice (then `.meta` for text files is reconsidered).

## ADR-037: Resource: any registered class saves and loads
**Status:** accepted
**Amended:** 2026-12-27 (each Resource file holds its ResourceId in its root; release copies are CBOR written by the cooker)
**Scope:** global
**Context:** In Godot, every Resource subclass is saved and loaded with its reflected properties, and the engine does the format; users write no serialization. Here, each data type had a format planned by hand (materials, scenes, generated textures), which means a second copy of each type's fields, and drafts described those fields twice. The editor inspector must show any saved type, so its field list must come from reflection.
**Why:** One mechanism for every saved type. Serialization, the editor, the cooker and the loader read one field list (the rule of ADR-031, one copy of each fact). A new type needs a class and a tag, not a format. Storing only fields that differ from the default keeps diffs short, as in Godot. Files of a type are named by content, not by extension, so one extension (`.res`) serves all resources and the tag decides the class. The id sits in the root, not in the data, so the editor and the loader find it without knowing the type's fields.
**Rejected:** a hand-written format per type (a second copy of the fields, and drift); schema files made in the editor as the only description (a shader's value types need C++, and the schema would not be checked at compile time); storing all fields (long diffs, and a changed default would not show in git); raw pointers and handles in resources (a file could not restore them); the class chosen by file extension (one extension per class does not scale); the id inside the data (a field that every type would carry and that a default could hide).
**Revisit if:** a saved field type cannot be described by reflection; defaults-only storage causes silent changes that the team cannot review; the editor must create new types, not only instances (then the schema question for materials opens again).

## ADR-038: binassets/ is part of the project tree; .meta holds ids
**Status:** accepted
**Amended:** 2026-12-27 (rewritten: `binassets/` is part of the project tree with no root setting; `.meta` holds only the ResourceId; `.meta` is created when a binary source is first found; the dev index is built on the user's request)
**Amended:** 2026-12-31 (`.meta` holds import settings as well as the ResourceId; human decision C1)
**Amended:** 2027-01-02 (the cook writes only the `nested_ids` field of a `.meta`, through save_nested_ids; reason: glTF ids must stay the same across cooks, and a headless cook in CI cannot depend on the editor having run first)
**Scope:** global
**Context:** Binary files (PNG, glTF, glb, audio) make git repositories large. Two snapshots (current and old) and garbage collection were considered and dropped by the human. Third-party tools update binaries in place. The first text kept a path in the `.meta`, relative to a `binassets/` root set per project, so that a tool could replace a file without the editor. The human then chose names that follow the place of the file, so that the path is the name and the `.meta` needs no path.
**Why:** The name of a binary source is its path from the project root, the same rule as for every other resource. One root means `res://` is never ambiguous. A `.meta` that holds only the id cannot go stale when a file moves or a folder is renamed; only the file's place changes, and the place is already the name. Git keeps the binary sources out of its history and tracks the `.meta` files that carry identity. The editor shows a missing file at once, with its id and path.
**Rejected:** Git LFS (a hosting service and quotas, verify); a content hash as the file name (every replaced file breaks its reference, and a renaming tool needs a rename step); sync and garbage collection inside the engine or cooker (the human chose external tools); a path in the `.meta` relative to a binassets root (goes stale on moves, and adds a root setting that makes `res://` ambiguous); a separate namespace for binary sources (two roots for one scheme); a dev scan at every start (slow on large projects; the scan runs on request).
**Revisit if:** a second project must share one `binassets/` tree; a silent replacement reaches a build and the warning is not enough (then the hash becomes a rule); the `.meta` tree becomes slow to scan; a binary type needs an import setting that cannot live in its `.meta` (then a sidecar with settings is a new decision).

## ADR-039: ResourceRef holds a slot and counts holders
**Status:** accepted
**Scope:** global
**Context:** Hot reload replaces the content of a loaded resource while other code holds it. A `shared_ptr` held by every holder would need each holder to be updated, or would keep the old content alive. Resource references appear in components, in materials and in other resources. An earlier draft had two types, AssetRef for loaded resources and ResourceRef for references, with the same job. The engine has no garbage collector, and memory eviction was dropped for v1.
**Why:** One owner for every loaded resource: its slot in resource_loader. Holders count their references, so the slot is freed exactly when nothing refers to it. Hot reload changes the content of the slot, and holders read the new content without changing anything. One type for one job removes the second model and its conversions. A nested resource has no id of its own, so it is not a slot; its parent owns it, as the rule for nested resources already says.
**Rejected:** a separate AssetRef type next to ResourceRef (two types for one job); `shared_ptr` in every holder (hot reload would need every holder updated, and old content stays alive while any holder keeps it); manual release calls (leaks and double releases, which agents often miss); memory eviction in v1 (no memory pressure is measured in Game 1, and eviction needs a policy first).
**Revisit if:** memory pressure on the mobile browser shows that unused resources must be dropped while a level is running (then eviction is decided); the editor needs holders that outlive their loader (then the loader's lifetime rule changes); reference cycles between resources become common in real projects (then the cycle rule of resource_loader B15 is reviewed).

## ADR-040: Threads: cook pool and transcode worker
**Status:** accepted
**Scope:** global
**Amended:** 2026-12-31 (the workers module also serves non-portal games; portal games stay single-threaded; hardware_concurrency counts logical CPUs)
**Context:** Cook of a level encodes hundreds of textures with SIMD encoders, which are limited by memory bandwidth. Web textures must be transcoded when they load; on the main thread that would stall the first frames. constraints.md forbade every thread before these needs were known.
**Why:** Half of the logical cores: SMT siblings share execution units and cache with SIMD encoders, so the second thread of a core adds little. The human chose the default and the override. Results ordered by ResourceId make the output independent of the pool size. One worker for transcoding keeps the main wasm free of threads.
**Rejected:** GPU encoding for releases (output depends on driver and GPU; release files must be byte-identical); a pool of all logical cores (little gain for SIMD, more memory in use); threads in the main web module (needs SharedArrayBuffer, which needs cross-origin isolation headers that a portal may not set; verify).
**Revisit if:** the measured cook of a release misses its budget with the default size; `hardware_concurrency` misleads on containers or big.LITTLE chips (the override is the workaround until then).

## ADR-041: Two executables: full editor, and headless without graphics libraries
**Status:** accepted
**Scope:** global
**Context:** Cook must run in CI and on a server without a GPU; the editor runs on the desktop. A headless build must not pull graphics libraries, and a single executable cannot promise that without a runtime split that the build cannot check.
**Why:** A separate executable makes the rule checkable: its dynamic dependencies are a build fact that CI can read. Both executables run the same commands from the same library, so automation and the editor cannot disagree.
**Rejected:** one executable with graphics libraries linked and a headless switch (the CI check would fail, and dlopen hides the dependency from the build); a CLI with its own cook code (two paths to test).
**Revisit if:** the two executables diverge in commands for a reason (then the command set moves into the library with a check per target); a platform cannot build the headless executable without graphics (then this rule is reconsidered).

## ADR-042: Web textures: KTX2, transcoded in a worker
**Status:** accepted
**Closes:** Q-028 (sdl_image and PNG on web), Q-029 (decompressed records: textures are stored as native blocks, other records stay ZIP), Q-037 (BC7 encoder: basisu)
**Scope:** global
**Context:** Three web payloads per texture (S3TC, ASTC, ETC2) multiplied the download. A transcoder in the main module would enlarge every game. The web build has to fit a VRAM budget per level, and the download budget is 50 to 250 MB.
**Why:** One KTX2 per texture serves every web device. Transcoding once per device and storing the native blocks in the browser cache means later loads run no transcoder. A worker keeps transcoding off the main thread without threads in the main module. A SIMD-only build is enough, because the human decided not to support devices without WASM SIMD.
**Rejected:** three web payloads per texture (size); KTX2 kept after transcoding (double storage; re-download after a cache loss is accepted); ETC1 for devices without ETC2 (no alpha; ETC2 is required by WebGL2, verify); ISPC, Compressonator, etcpak and bc7enc as encoders of this path (ISPC is frozen, Compressonator is too large for the build, the basisu encoder covers native and web); ASTC on desktop (emulated on some drivers); ETC1S only (weaker on normals and small details; kept as a per-texture option).
**Revisit if:** transcoding on the Nokia 5.4 exceeds the budget; a device class loses the last format of its chain; a target browser drops ETC2 or EAC; the duplicated network cost of Q-042 becomes large.
