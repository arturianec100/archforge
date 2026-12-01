# Module Draft: scene_loader

Exploratory pre-contract draft (precedes `docs/modules/scene_loader.md`).

- **Identity & placement**
  - **Proposed name**: `scene_loader` (alternatives: `prefabs`, `scene_io`, `subscenes`)
  - **Roadmap phase(s)**: `P5`
  - **Scope**: Scene and prefab serialization (JSON in dev, CBOR in release), sub-scene/prefab instancing with property overrides, entity UID remapping across additive loads, and asynchronous scene loading/saving via `vfs` and `resource_loader`.
  - **Non-goals / boundaries**:
    - NOT `ecs` (does not define runtime `World`, `Entity`, component storage, or update phases; populates and reads an `ecs::World`)
    - NOT `scene` (does not run per-frame transform interpolation)
    - NOT `savegame` (does not store player progression slots or checkpoint diffs in `user://`; handles authored scenes and prefabs in `res://` and editor files)
    - NOT `serialization` (uses `serialization` codecs; does not implement JSON/CBOR parsers)
  - **Likely dependencies**: `common`, `logging`, `eventloop`, `reflection`, `serialization`, `vfs`, `resource_loader`, `ecs`, `scene`
  - **Likely consumers**: `game_framework`, `editor_state`, `editor_panels`, `cooker` (validates/transcodes scenes), `loading_screen`

## 1. Typical features (baseline in popular game engines)
- **Human-readable JSON scenes (dev) & compact CBOR scenes (release)**
  - Load/save full scenes (`Entity` list, `EntityUid`, parent/child hierarchy, reflected components) identically across JSON and CBOR
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 5 exit demo: JSON scene loads, simulates, saves identically)
    - **Web / headless note**: Async via `vfs` + `resource_loader`; tested headlessly with `MemoryVfs` + `eventloop::FakeLoop`.
- **Prefabs & nested sub-scene instancing with overrides**
  - Reusable `.prefab` assets instantiated multiple times into a `World`, supporting nested prefabs and per-instance component/field overrides without duplicating unchanged fields
    - **Game 1 relevance**: `required` (trees, rocks, pickups, enemies, props in Game 1 levels)
    - **Web / headless note**: Prefab definitions cached once via `resource_loader`, instantiated cleanly on demand in memory.
- **Additive multi-scene loading & unloading**
  - Load multiple scene slices into one `ecs::World` tagged by `SceneMember` (`ecs`) and unload an entire scene cleanly without touching persistent entities (e.g., player/HUD/camera)
    - **Game 1 relevance**: `required` (transitioning levels cleanly, open-world chunk streaming seam in §5 of roadmap)
    - **Web / headless note**: Pairs naturally with `bundles` split chunks (`level1`, `level2`).
- **Entity reference ID remapping**
  - Remapping serialized `EntityUid` cross-references cleanly when a prefab is instantiated twice in the same world (so Enemy A's AI target points to Enemy A's weapon child, not Enemy B's!)
    - **Game 1 relevance**: `required`
    - **Web / headless note**: Purely deterministic UUID/hash remapping during instantiation, unit-tested in `doctest`.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Three-way prefab merge & live prefab propagation in editor**
  - **What it is**: Editing a base `.prefab` automatically propagates non-overridden field changes into all open instances inside `editor_state` without clobbering instance-specific overrides (position, tint, custom loot ID).
  - **Where seen**: Unity Nested Prefabs (2018.3+), Unreal Blueprint/Level Instances.
  - **Value vs cost for archforge**: Huge ergonomic win during Phase 10/13 level building if built cleanly on `reflection` structural diffs; manageable if restricted to 1–2 nesting levels or deterministic path-override lists.
  - **Status**: `prototype spike`
- **Time-sliced scene instantiation (`instantiate_budgeted`)**
  - **What it is**: Spreading creation of 500 entities and physics bodies from an already-loaded scene template across multiple `eventloop` turns within a 2 ms per-frame budget so background level streaming never causes a frame drop.
  - **Where seen**: Unreal Level Streaming `LevelStreaming` time slicing, bespoke open-world Unity plugins.
  - **Value vs cost for archforge**: Great future seam for open-world streaming (§5 of roadmap); easy to keep behind the async `Task` API of `load_scene`.
  - **Status**: `defer (keep seam)`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Atomic "stage-then-swap" load with rollback on partial asset failure**
  - **Concept**: Async `load_scene` first fetches and decodes the scene file + all transitive `AssetId` dependencies (`resource_loader`) via `eventloop::all` before mutating the target `ecs::World`; only after every dependency succeeds (or passes explicit fallback policy) does it commit entities into `World` in a single sync-point batch—cancelling the `Task` mid-flight leaves `World` completely untouched!
  - **Why meaningful in this module**: Prevents half-loaded invisible levels or leaked orphan entities when a player quits/switches scenes or loses mobile network mid-load (`eventloop` B8 + ADR-009).
  - **Prerequisite / seam needed**: `eventloop::Task` + `resource_loader` asset pin staging.
  - **Feasibility**: `cheap experiment`
- **Deterministic JSON round-trip canonicalizer for AI & Git review**
  - **Concept**: Saving a scene emits stable canonical field/entity ordering (depth-first hierarchy order, sorted component names, default-elided fields), so `save(load(scene.json))` produces a **byte-identical** diff when nothing changed—directly testing Phase 5's exit criterion ("saves back identically")!
  - **Why meaningful in this module**: Stops Git diffs from churning 10,000 lines when an editor touches one prop, and makes LLM-generated/edited scenes trivially diff-reviewable.
  - **Prerequisite / seam needed**: Deterministic `serialization` JSON writer + deterministic `ecs` `Children` ordering.
  - **Feasibility**: `cheap experiment`
- **Self-contained mod-overlay scene patcher (`SceneDelta`)**
  - **Concept**: Alongside full `.scene` files, supports small declarative patch files (`add_entity`, `override_component`, `remove_uid`) loaded from `vfs` overlay mounts without copying or duplicating the entire base level JSON!
  - **Why meaningful in this module**: Enables lightweight modding (`README.md`) and clean level variants using the exact same `reflection` patch machinery as prefabs.
  - **Prerequisite / seam needed**: `vfs` overlays + `reflection` property-path patches.
  - **Feasibility**: `needs spike`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Prefab storage model (delta path overrides vs full snapshot copy)**
  - **Question**: Does an instantiated prefab in a scene file store a reference `prefab_asset_id` + only overridden property deltas, OR flatten/bake a copy of all components inline at save time?
  - **Candidate options**:
    - Option A: Referenced `prefab: AssetId` + explicit list of `(local_entity_uid, component_type, field_path -> value)` overrides (plus optional added/removed child entities).
    - Option B: Flattened snapshot copy (changing the base prefab never updates existing placed props in scenes).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `scene_loader`, `editor_panels` (showing bold overridden fields & "revert to prefab"), `editor_state` (undo/redo on prefab instances), `cooker` (scene dependency extraction & flattening if desired).
    - **Affected artifacts / data**: Every `.scene` and `.prefab` file in `res://`!
    - **Behavioral breakage**: Reversing from flattened to delta loses prefab-link provenance for every existing placed asset in Game 1 levels.
  - **Containment seam (if any)**: Author scenes with Option A (prefab ref + overrides), while allowing `cooker` in release builds to optionally pre-resolve/flatten prefab hierarchies into fast binary CBOR load tables if runtime merge proves slow.
  - **Tentative pick**: Option A (referenced prefab + property overrides in authored scenes, optional cooker pre-bake seam).

- **Entity cross-reference & prefab-local UID remapping rule**
  - **Question**: How are `EntityUid` references inside components (e.g., `Door.target_switch`, `Camera.follow_target`, `Parent`) serialized so the same prefab instantiated N times gets distinct valid IDs?
  - **Candidate options**:
    - Option A: Hierarchical deterministic / seeded UID derivation on instantiation (`instance_seed ^ prefab_local_uid`, or persistent remapping table stored in the scene override block so overrides and external links into a prefab instance remain stable across reloads!).
    - Option B: Random UUID regenerated on every instantiation without a stable seed/table.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ecs`, `savegame` (saving runtime state of placed scene entities!), `editor_state`, `game_framework`.
    - **Affected artifacts / data**: All scene files with overrides targeting prefab children, and all player `user://` save files referring to scene entities!
    - **Behavioral breakage**: Non-deterministic random UIDs on load break `savegame` matching ("did the player already open Chest #42?") and break editor scene round-trip identity!
  - **Containment seam (if any)**: Represent cross-entity links via a dedicated reflected `EntityRef` type (`EntityUid` + deterministic instance-derivation `combine_uid(instance_uid, child_local_uid)`).
  - **Tentative pick**: Option A (deterministic hierarchical UID derivation `combine(instance_uid, prefab_child_uid)` so instantiated entities keep stable reproducible `EntityUid`s across runs and saves).

- **Async loading & external `AssetId` pre-declaration contract**
  - **Question**: Must `scene_loader` be able to discover every asset dependency of a scene without parsing every component blob manually, or does it gather dependencies by scanning parsed component fields?
  - **Candidate options**:
    - Option A: Scene/prefab header carries a sorted `asset_deps: AssetId[]` manifest section (maintained automatically on save/cook) so `resource_loader` and `loading_screen` start fetching all meshes/textures/sounds concurrently with parsing!
    - Option B: Sequential waterfall loading (load scene JSON -> parse entities -> discover texture -> fetch -> parse next).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker`, `resource_loader`, `loading_screen`, `bundles`, `serialization`.
    - **Affected artifacts / data**: Every `.scene`/`.prefab` header format and `AssetCatalog`.
    - **Behavioral breakage**: Waterfall loading destroys the 3–10 s browser startup budget on high-latency mobile connections!
  - **Containment seam (if any)**: Automatically regenerate the header `deps` list from `reflection` traversal whenever saving or cooking a scene.
  - **Tentative pick**: Option A (header dependency table emitted on save/cook enabling parallel prefetch via `resource_loader`).
