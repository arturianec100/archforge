# Module Draft: ecs

Exploratory pre-contract draft (precedes `docs/modules/ecs.md`).

- **Identity & placement**
  - **Proposed name**: `ecs` (alternatives: `world`, `entity_world`, `ecs_core`)
  - **Roadmap phase(s)**: `P5`
  - **Scope**: Engine-owned `entt::registry` wrapper centered around a non-global `World` class (`ADR-007`), deferred structural changes via a command buffer applied at explicit sync points, parent/child hierarchy components (explicit `Children` list), scene membership component, non-ECS entity handle/facade ergonomics, reflected component registration, system update phases, and an EnTT signal/dispatcher event bus.
  - **Non-goals / boundaries**:
    - NOT `math` (does not define `Transform` or SoA transform batch math)
    - NOT `scene` (does not own previous/current render transform state, interpolation, or teleport rules)
    - NOT `scene_loader` (does not parse scene/prefab JSON/CBOR files or resolve async asset loads)
    - NOT `game_framework` (provides low-level world/entity/component/system primitives; does not implement gameplay behavior scripts, triggers, or quests)
  - **Likely dependencies**: `common`, `logging`, `math`, `reflection`, `eventloop`, `entt` (kept behind `ecs` API where practical)
  - **Likely consumers**: `scene`, `scene_loader`, `render_extract`, `physics`, `rigging`, `audio`, `game_framework`, `editor_state`, `editor_panels`, `editor_viewport`, `savegame`

## 1. Typical features (baseline in popular game engines)
- **Instantiable `World` & generational `Entity` handles**
  - Non-global `World` objects (supports multiple worlds simultaneously: runtime level, editor preview/play-mode snapshot, headless test worlds), O(1) generational `Entity` handle validity checks (`world.alive(e)`)
    - **Game 1 relevance**: `required` (`ADR-007` + Phase 10 play/stop snapshot & restore)
    - **Web / headless note**: Completely headless; runs identically in `doctest` on Linux and WASM.
- **Deferred structural command buffer (`CommandBuffer`)**
  - Queuing entity creation, destruction, component add/remove, and reparenting safely during iteration or physics/gameplay callbacks, flushed deterministically at explicit phase sync points
    - **Game 1 relevance**: `required` (prevents iterator/view invalidation and dangling component refs during system loops)
    - **Web / headless note**: Single-threaded command buffer avoids locking on `wasm32`, while preserving the seam for parallel multi-threaded system execution later!
- **Parent/child hierarchy & scene membership**
  - Explicit `Parent` + `Children` (`std::vector` / small-vector) tree components with safe cycle prevention, ordered siblings, reparenting, subtree destruction, and `SceneMember` tagging for additive scenes/sub-scenes
    - **Game 1 relevance**: `required` (Phase 5 exit demo: scene hierarchy)
    - **Web / headless note**: Topological depth/dirty propagation supports batching via `math` SoA transform composition.
- **Reflected component registry & facade views**
  - Unified component registration tying `entt` storage to `reflection` (`add_component_by_type`, `get_component_any`, `enumerate_components`), plus ergonomic `EntityRef` / `EntityView` non-ECS wrappers for gameplay code
    - **Game 1 relevance**: `required` (inspector, serialization, undo/redo, gameplay)
    - **Web / headless note**: Avoids exposing raw `entt::registry` everywhere; guards template instantiation overhead in WASM.
- **System scheduler / update phases & event dispatcher**
  - Ordered update phases (`Input`, `FixedPhysics`, `Gameplay`, `TransformSync`, `PreRender`, etc.) + typed event bus (`emit` / `sink` / queued events flushed per phase)
    - **Game 1 relevance**: `required`
    - **Web / headless note**: Maps cleanly onto `eventloop::on_fixed` and `eventloop::on_frame` stages; explicit read/write access metadata prepares the Phase 5 §5 seam for future multi-threaded SIMD jobs.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **World snapshot / deep clone & structural diffing (`WorldSnapshot`)**
  - **What it is**: Fast binary/in-memory capture and restoration of an entire `World` (or marked subset) using `reflection` / EnTT storage copy traits, plus structural diffing between edit-time and play-time worlds.
  - **Where seen**: Unity DOTS `World` serialization, Unreal PIE (`Play-In-Editor`) world duplication, Flecs snapshots.
  - **Value vs cost for archforge**: Directly powers Phase 10 Editor "Play / Stop in editor (snapshot & restore scene)" without saving/reloading JSON from disk on every Play press!
  - **Status**: `prototype spike`
- **Archetype / relation queries or component change observers (`on_construct` / `on_destroy` / `Modified<T>`)**
  - **What it is**: Reactive tracking of components added, updated, or removed since last sync point so `physics`, `render_extract`, and `editor_panels` only process dirty entities rather than scanning unchanged static props.
  - **Where seen**: EnTT `observer` / `reactive`, Bevy `Changed<T>` / `Added<T>`, Flecs relationships.
  - **Value vs cost for archforge**: Great speedup for transform propagation and Jolt body sync in scenes with hundreds of static stylized meshes on Snapdragon 662.
  - **Status**: `prototype spike`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Static system read/write access declarations validated at runtime in dev**
  - **Concept**: Systems register with explicit `Reads<...>` / `Writes<...>` component lists (for the Phase 5 future multi-threaded seam); in single-threaded dev/test builds, `World` checks that no nested callback or sub-system violates declared access or mutates un-buffered structure mid-iteration (`check` per ADR-009).
  - **Why meaningful in this module**: Enforces `_GLOBAL_ROADMAP.md` §5 ("explicit system read/write sets" for future multi-threaded SIMD updates) immediately without paying any multithreading runtime cost on `wasm32`!
  - **Prerequisite / seam needed**: `logging::check` + system descriptor registration.
  - **Feasibility**: `cheap experiment`
- **Module-pack-friendly `EntityRef` facade hiding EnTT template heavy headers**
  - **Concept**: Gameplay and editor headers interact with `World` and `EntityRef` via lightweight forward-declarable handles and reflection-backed type IDs rather than forcing `<entt/entt.hpp>` into every consumer translation unit.
  - **Why meaningful in this module**: Dramatically improves incremental C++ compile times (`docs/constraints.md`) and keeps agent module packs well under the 25k token cap (`docs/README.md`).
  - **Prerequisite / seam needed**: `reflection` `TypeId` + thin non-templated wrappers alongside typed `view<Ts...>()` opt-in header for hot engine loops.
  - **Feasibility**: `cheap experiment`
- **Deterministic entity creation & command-flush replay trace**
  - **Concept**: Every command buffer flush can optionally emit a compact deterministic journal of structural ops (spawn, destroy, reparent, component patch) replayable on a fresh `World` in `doctest`.
  - **Why meaningful in this module**: Gives `editor_state` undo/redo and bug reproduction exact structural reproducibility with almost zero extra code.
  - **Prerequisite / seam needed**: `CommandBuffer` explicit op variant + `reflection` component copy.
  - **Feasibility**: `needs spike`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Entity identity model (`Entity` runtime handle vs persistent `EntityUid` across saves/scenes/undo)**
  - **Question**: How do serialized scenes (`scene_loader`), inspector selections, undo commands (`editor_state`), and `savegame` refer to entities when `entt::entity` IDs recycle across runs and reloads?
  - **Candidate options**:
    - Option A: Separate `Entity` (fast 32/64-bit runtime generational `entt::entity` handle in `World`) from optional persistent `EntityUid` (stable 64-bit/UUID component assigned to authored/saved entities and indexed by a `World` map for O(1) lookup).
    - Option B: Expose raw `entt::entity` everywhere and renumber references during every load/save.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `scene_loader`, `editor_state` (undo/redo referencing deleted-then-restored entities!), `savegame`, `game_framework` (door-to-switch target links!), `editor_panels`.
    - **Affected artifacts / data**: All authored scenes, prefabs, and player saves referencing cross-entity links.
    - **Behavioral breakage**: Raw runtime IDs dangle immediately after undo/redo delete+restore or additive scene loads.
  - **Containment seam (if any)**: Make `EntityRef` / `Entity` strictly runtime-only and introduce `EntityUid` (`Guid`/`uint64_t`) from day one for any persistent/undoable cross-entity reference.
  - **Tentative pick**: Option A (runtime `Entity` handle + persistent `EntityUid` component with `World` lookup index).

- **Deferred `CommandBuffer` vs immediate structural mutation semantics**
  - **Question**: Are entity destroy, component add/remove, and reparent operations applied immediately or buffered until the end of the current system/sync point?
  - **Candidate options**:
    - Option A: Structural mutations inside system updates go through `CommandBuffer` (flushed at well-defined sync points between phases); direct immediate mutation methods exist only outside active views (guarded by `check` if called mid-iteration, and used by `scene_loader` / `editor_state` at sync points).
    - Option B: Immediate `registry.emplace`/`destroy` anywhere at any time.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `game_framework`, `physics` contact callbacks, `scene_loader`, `editor_state`, `rigging`, `render_extract`.
    - **Affected artifacts / data**: None on disk, but impacts every script/system assumption about when a spawned entity becomes queryable!
    - **Behavioral breakage**: Switching from immediate to deferred breaks gameplay scripts expecting `auto* comp = get()` on the very next line after `spawn()`; switching from deferred to immediate breaks view iteration safety and blocks future multi-threaded system execution (`_GLOBAL_ROADMAP.md` §5).
  - **Containment seam (if any)**: Provide `create_deferred` / `CommandBuffer` inside systems, plus immediate `World` mutations only at explicit non-iterating boundary points (with `EntityBuilder` returning pre-filled component values or handle before flush).
  - **Tentative pick**: Option A (`CommandBuffer` during system execution + explicit sync-point flushes between update phases).

- **Hierarchy representation & transform ownership (`Parent`/`Children` + `Transform` split with `scene`)**
  - **Question**: How are parent-child links stored, and where do local vs world vs interpolated render transforms live across `math`, `ecs`, and `scene`?
  - **Candidate options**:
    - Option A: `ecs` owns `Parent` + explicit `Children` list + `LocalTransform` (`math::Transform`) + `WorldTransform` (cached composed transform updated at transform sync), while `scene` owns `PrevTransform` / `TeleportTag` render-interpolation state over those transforms.
    - Option B: Doubly-linked sibling intrusive components (`FirstChild`, `NextSibling`) or storing hierarchy inside `scene` outside `ecs`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `scene`, `render_extract`, `scene_loader`, `editor_panels` (tree order!), `editor_viewport` (gizmo parenting), `physics`, `rigging`.
    - **Affected artifacts / data**: Serialized child ordering in JSON/CBOR scenes and prefabs.
    - **Behavioral breakage**: Changing `Children` storage affects sibling determinism in editor tree UI and transform-propagation traversal loops.
  - **Containment seam (if any)**: Expose hierarchy operations (`set_parent`, `children`, `reparent_at`) through `World` helper functions rather than letting callers mutate `Parent`/`Children` fields directly.
  - **Tentative pick**: Option A (encapsulated `Parent` + explicit ordered `Children` component inside `ecs`, synced in topological level order).

- **EnTT isolation boundary (`ADR-003` third-party isolation)**
  - **Question**: Should `entt::registry`, `entt::entity`, and `entt::dispatcher` appear in public `ecs` headers or stay encapsulated behind `arf::ecs` types?
  - **Candidate options**:
    - Option A: `World`, `Entity`, `CommandBuffer`, and `EventBus` wrap EnTT privately (or expose a minimal template wrapper header only for hot engine iteration, never raw `entt::registry&` in public game/editor APIs).
    - Option B: Publicly inherit from or expose `entt::registry&` everywhere.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `game_framework`, `scene_loader`, `render_extract`, `physics`, `editor_state`, `editor_panels`, `savegame`.
    - **Affected artifacts / data**: Module packs (leaking raw `entt` internals exposes unconstrained mutations bypassing `CommandBuffer` and `reflection` hooks!).
    - **Behavioral breakage**: Direct `registry.destroy()` calls bypass `Children` cleanup, `SceneMember` unlinking, `EntityUid` index removal, and command-buffer safety.
  - **Containment seam (if any)**: Strictly keep `entt::registry` private inside `World`, exposing safe typed `each<Ts...>()` / `view<Ts...>()` templates and `EntityRef` facades.
  - **Tentative pick**: Option A (`entt::registry` owned privately inside `World`, enforcing hierarchy/command-buffer invariants).
