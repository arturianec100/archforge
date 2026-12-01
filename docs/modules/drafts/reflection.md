# Module Draft: reflection

Exploratory pre-contract draft (precedes `docs/modules/reflection.md`).

- **Identity & placement**
  - **Proposed name**: `reflection` (alternatives: `meta`, `typeinfo`, `rtti`)
  - **Roadmap phase(s)**: `P2`
  - **Scope**: Unified engine-facing compile-time (`reflect`) and runtime (`entt::meta`) type and field registry with metadata attributes (ranges, hidden, read-only, tooltips, categories), isolated so C++26 static reflection can replace the backend without breaking consumers.
  - **Non-goals / boundaries**:
    - NOT `serialization` (does not implement JSON/CBOR encoding or schema migrations)
    - NOT `editor_panels` (does not draw inspector widgets, only provides field descriptors and attributes)
    - NOT `observables` (does not track reactive dependency graphs or emit change events)
  - **Likely dependencies**: `common`, `reflect` (compile-time library), `entt` (`entt::meta`)
  - **Likely consumers**: `serialization`, `config`, `ecs`, `scene_loader`, `renderer` (material parameter blocks), `tween`, `observables`, `editor_state`, `editor_panels`, `savegame`

## 1. Typical features (baseline in popular game engines)
- **Struct/class field reflection & type traversal**
  - Enumerate fields by name, type, offset/accessor, read/write via type-erased view (`TypeDesc`, `FieldDesc`, `AnyRef` / `AnyConstRef`)
    - **Game 1 relevance**: `required` (serialization, editor inspector, material params, tweening)
    - **Web / headless note**: Must compile cleanly under `-fno-exceptions` and `-fno-rtti` (no `typeid` / `dynamic_cast`); watch template instantiation bloat on WASM binary size.
- **Enum reflection**
  - Value-to-name and name-to-value conversion, bitflag enum metadata (e.g., `PauseReason` / collision layers)
    - **Game 1 relevance**: `required`
    - **Web / headless note**: `reflect` handles enum names at compile time with zero runtime heap allocations when kept concise.
- **Field metadata / editor attributes**
  - `Range(min, max)`, `Step`, `Hidden`, `ReadOnly`, `Tooltip`, `Category`, `Color`, `AssetFilter`
    - **Game 1 relevance**: `required` (editor inspector, config validation, shader param UI)
    - **Web / headless note**: Strippable from release WASM builds (`ARF_STRIP_EDITOR_META` or similar compile flag) to save precious MBs toward the 5–20 MB download budget!
- **Container & vocabulary adapters**
  - Uniform inspection of `std::vector`, `flat_map`, `std::optional`, `expected`, `Handle<T>`, `AssetId`, `std::string`, `std::variant`
    - **Game 1 relevance**: `required`
    - **Web / headless note**: Use type-erased sequence/map view interfaces rather than instantiating heavy virtual wrappers per container element.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Structural diffing & three-way prefab patching at the reflection layer**
  - **What it is**: Computing minimal property-path deltas between two reflected instances (archetype vs override) and applying/reversing patches generically.
  - **Where seen**: Unreal `PropertyChain` delta serialization, Unity `SerializedProperty` prefab overrides, bespoke C++ RTTR plugins.
  - **Value vs cost for archforge**: Powers both `editor_state` undo/redo and `scene_loader` prefab overrides with a single shared mechanism instead of reimplementing field walking twice.
  - **Status**: `prototype spike`
- **Custom property path expressions (`"transform.position.x"`, `"materials[0].tint"`)**
  - **What it is**: Fast compiled/parsed property-path handles (`PropertyPath`) allowing direct read/write without walking maps of strings per frame.
  - **Where seen**: Godot `NodePath` / `PropertyPath`, Unreal `PropertyAccess` compiled bytecode.
  - **Value vs cost for archforge**: Huge enabler for `tween` and `observables` binding directly to reflected fields at near-zero overhead.
  - **Status**: `prototype spike`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Zero-metadata-bloat WASM profile with compile-time attribute stripping**
  - **Concept**: Attributes like `Tooltip`, `Category`, `Range`, and even non-serialized debug fields compile to empty types (`[[no_unique_address]]` / `if constexpr`) in release WASM builds, leaving only compact binary type/field hashes needed by CBOR deserialization.
  - **Why meaningful in this module**: Standard engines (Unreal `UHT`, Godot `ClassDB`) ship full editor strings into runtime builds, inflating WASM download size; stripping non-runtime metadata preserves `archforge`'s 5 MB "Excellent" WASM target.
  - **Prerequisite / seam needed**: `CMake` release-wasm feature flag + separate serialization field keys vs human display names.
  - **Feasibility**: `cheap experiment`
- **LLM-readable schema export straight from compiled C++ headers**
  - **Concept**: A small desktop/test utility walks `reflection` metadata and emits concise JSON-Schema / Markdown contract summaries (field types, ranges, tooltips, invariants) for inclusion in module packs or modder docs.
  - **Why meaningful in this module**: Aligns directly with `README.md` ("mods are written by giving an LLM the module documents and header files") and validates that scene/config schemas stay synchronized with C++ types.
  - **Prerequisite / seam needed**: `serialization` (JSON writer) + `cooker`/test runner hook.
  - **Feasibility**: `cheap experiment`
- **Drop-in C++26 `<meta>` backend seam validated via `reflect` AST parity tests**
  - **Concept**: Public reflection API accepts only `std::meta`-compatible concepts (aggregate traversal, explicit opt-in metadata specialization, no runtime string-macro registration needed in consumer code), verified in `doctest` to work without RTTI or preprocessor codegen.
  - **Why meaningful in this module**: `_GLOBAL_ROADMAP.md` explicitly mandates keeping the API isolated so C++26 reflection replaces the backend seamlessly later.
  - **Prerequisite / seam needed**: Clean separation between `reflect`-backed compile-time traits and `entt::meta` dynamic registry.
  - **Feasibility**: `needs spike`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Type-registration mechanism (non-intrusive traits/templates vs intrusive macros inside structs)**
  - **Question**: How do modules and games declare a type and its fields as reflected?
  - **Candidate options**:
    - Option A: Non-intrusive specialization / macro-free `reflect` aggregates + optional external metadata trait specialization (`ARF_REFLECT_META(Type, ...)` or template specialization) plus explicit `register_types()` for dynamic ECS/editor lookup.
    - Option B: Intrusive `REFLECT_BODY()` macros inside every component/struct, or external code generator (Clang AST parser / UHT-like pre-build step).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: Every reflected struct across `math`, `config`, `ecs`, `scene`, `physics`, `renderer`, `rigging`, `game_framework`, and all user/mod gameplay components.
    - **Affected artifacts / data**: Build pipeline (`CMake`) if a codegen tool is introduced, plus every header file read by LLM coding agents.
    - **Behavioral breakage**: Moving from non-intrusive to intrusive/codegen breaks header-only POD cleanliness, bloats module packs, and forces build-system dependencies.
  - **Containment seam (if any)**: Keep `reflection` registration isolated behind `arf::reflection` helper traits so swapping `reflect` -> C++26 `^^T` requires touching only `reflection`'s trait header, not every component definition.
  - **Tentative pick**: Option A (non-intrusive `reflect` for public aggregates + external metadata trait specialization, with a single `register_type<T>()` hook into `entt::meta` for runtime lookup).

- **Stable type & field identity (`hashed_string` stable IDs vs compiler `typeid` / runtime counters)**
  - **Question**: How are reflected types and fields identified across processes, serialized files, and builds?
  - **Candidate options**:
    - Option A: Canonical explicit/demangled name string + compile-time `hashed_string` (`entt::hashed_string`) with collision check in dev builds.
    - Option B: Sequential registration integers or compiler-dependent `type_info::name()`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `serialization`, `ecs` (component storage/lookup), `scene_loader`, `savegame`, `editor_panels`, `observables`.
    - **Affected artifacts / data**: Every JSON/CBOR scene, prefab, material asset, and player `user://` save file becomes unreadable if IDs change across compiler updates or registration order changes.
    - **Behavioral breakage**: GCC, Clang, and Emscripten mangle `type_info` differently; sequential IDs break whenever any module adds/reorders a component.
  - **Containment seam (if any)**: Separate `TypeId` (stable hash of canonical `arf::...` name) from transient runtime slot indices, and require explicit stable names when renaming C++ structs.
  - **Tentative pick**: Option A (canonical string + compile-time `hashed_string`, verified duplicate-free on registration).

- **Unified read/write access abstraction (`AnyRef` / `AnyConstRef` vs `entt::meta_any` leakage)**
  - **Question**: Do downstream modules (`serialization`, `editor_panels`, `tween`, `observables`) use engine-owned `arf::reflection` types (`TypeDesc`, `FieldDesc`, `AnyRef`) or `entt::meta_*` directly?
  - **Candidate options**:
    - Option A: Engine-owned thin non-owning views (`AnyRef`, `AnyConstRef`, `TypeDesc`, `SequenceView`, `MapView`) wrapping `entt::meta` / `reflect`.
    - Option B: Expose `entt::meta_type` and `entt::meta_any` directly in the public API.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `serialization`, `tween`, `observables`, `editor_state`, `editor_panels`, `scene_loader`, `savegame`, `renderer`.
    - **Affected artifacts / data**: None directly on disk, but massive C++ API rewrite across 8+ modules.
    - **Behavioral breakage**: `entt::meta_any` small-buffer/copy semantics and lack of rich attribute views leak everywhere, making future C++26 reflection migration practically impossible without rewriting every consumer.
  - **Containment seam (if any)**: Strict ADR-003 rule: third-party types (`entt::meta_*`, `reflect::*`) stay private inside `reflection`'s implementation.
  - **Tentative pick**: Option A (engine-owned `TypeDesc` / `FieldDesc` / `AnyRef` facade).

- **Default constructibility & private/invariant-guarded types contract**
  - **Question**: Does `reflection` mutate struct fields directly in-place via member pointers, or also support getter/setter pairs that enforce invariants?
  - **Candidate options**:
    - Option A: Support both direct field access (for simple POD structs) and validated getter/setter property bindings (returning bool / triggering `check` or clamping), always notifying via an explicit post-edit hook when mutated by tools/deserializers.
    - Option B: Raw `offsetof`/member-pointer writes everywhere.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `physics`, `scene`, `renderer` (GPU dirty state), `editor_panels`, `editor_state`, `serialization`.
    - **Affected artifacts / data**: None on disk, but forces callers into either fragile post-load fixups or invalid mid-edit states.
    - **Behavioral breakage**: Raw memory writes bypass invariants (e.g., negative `Clock::scale`, unnormalized `quat`, out-of-range collider radius), violating ADR-009.
  - **Containment seam (if any)**: Every reflected `FieldDesc` reads/writes through uniform accessor function pointers (which compile down to direct member access for PODs or validated setter calls for invariant types).
  - **Tentative pick**: Option A (uniform accessor wrappers supporting both direct POD fields and setter-validated properties).
