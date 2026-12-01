# Module Draft: editor_state

Exploratory pre-contract draft (precedes `docs/modules/editor_state.md`).

- **Identity & placement**
  - **Proposed name**: `editor_state` (alternatives: `editor_core`, `editor_host`, `undo_redo`)
  - **Roadmap phase(s)**: `P10`
  - **Scope**: In-engine editor mode host (`editor/`), play/stop scene snapshot and restore, command-based undo/redo built on `reflection` property diffs and entity snapshots, editor selection & dirty state tracking, and `cooker` re-cook / hot-reload coordination.
  - **Non-goals / boundaries**:
    - NOT `editor_panels` (owns zero UI markup, widgets, or panel layout; exposes reactive `observables` state that panels render)
    - NOT `editor_viewport` (owns zero 3D camera math, picking raycasts, or transform gizmo geometry)
    - NOT an `engine/` module (`platform.md` rule: engine modules contain zero editor-only code; lives under `editor/`)
  - **Likely dependencies**: `common`, `logging`, `eventloop`, `reflection`, `serialization`, `vfs`, `ecs`, `scene`, `scene_loader`, `observables`, `resource_loader`, `cooker` (desktop dev)
  - **Likely consumers**: `editor_panels`, `editor_viewport`, `editor/main.cpp`

## 1. Typical features (baseline in popular game engines)
- **Command-based Undo / Redo stack (`UndoHistory`)**
  - Coalesceable property edits (slider/gizmo drags merge into one undo step via merge keys), multi-entity batch commands, structural commands (create/delete/reparent/instantiate prefab preserving exact `EntityUid` and sibling order), clean `undo()` / `redo()` state tracking
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 10: undo/redo & level editing)
    - **Web / headless note**: Pure in-memory command stack operating on `ecs::World`; thoroughly headless-testable in `doctest`!
- **Play-In-Editor (PIE) snapshot & restore (`Edit` <-> `Play` mode)**
  - Snapshot the edit scene cleanly before running physics/gameplay systems (`simulation_clock()` active), allow live gameplay testing inside the editor, and restore the exact pre-play `EditWorld` cleanly on Stop
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 10: play/stop in editor)
    - **Web / headless note**: Works identically in headless `doctest` (run 60 frames in Play, hit Stop, assert scene equals original edit snapshot!).
- **Selection, active scene & dirty-state management**
  - Primary selection + multi-selection (`std::vector<EntityUid>`), active asset selection, unsaved-changes dirty flag, and `QuitRequested` close-prompt coordination (`platform.md` B25)
    - **Game 1 relevance**: `required`
    - **Web / headless note**: Exposes `observables` properties consumed directly by `editor_panels` and `editor_viewport`.
- **Save / Load & Cooker re-cook / hot-reload orchestration**
  - Explicit scene save (`scene_loader`) in JSON, desktop file-watch triggers invoking `cooker` incremental re-cook + notifying `resource_loader` hot-reload without clobbering unsaved scene edits
    - **Game 1 relevance**: `required` (Phase 10 asset browser + re-cook on change)
    - **Web / headless note**: Re-cook hooks are desktop-only; web editor mode gracefully disables local filesystem `cooker` execution while keeping undo/redo and scene editing functional.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Undoable cross-entity selection & camera bookmark sync**
  - **What it is**: Optionally recording selection changes or storing a clean visual diff summary (`"Moved 3 Trees"`, `"Changed Water.foam_scale"`) in the undo history menu so developers can browse and jump back to any named edit checkpoint.
  - **Where seen**: Photoshop History panel, Blender Undo History list, Unreal Transaction History.
  - **Value vs cost for archforge**: Almost free once `EditorCommand` carries a short human-readable label; huge UX upgrade over blind Ctrl+Z!
  - **Status**: `prototype spike`
- **Live Play-mode "Keep Changes" / component copy-back**
  - **What it is**: Allowing a designer to tweak lighting, water foam, or third-person camera settings during Play mode and commit specific changed component fields back into the Edit scene after Stop.
  - **Where seen**: Unreal "Keep Simulation Changes" (`K` shortcut), Unity Play Mode Saver plugins.
  - **Value vs cost for archforge**: Very helpful when tuning physics/camera feel live; simple if built on `reflection` structural diffing between `PlayWorld` and `EditWorld`!
  - **Status**: `defer (keep seam)`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Transaction-verified `Undo` invariant tests (`Edit -> Undo == Original`)**
  - **Concept**: A built-in debug/test assertion mode that snapshots serialized canonical scene JSON before a command runs, executes `do() -> undo()`, and verifies byte-identical scene output in `doctest` for every command type (property edit, reparent, delete subtree, prefab override)!
  - **Why meaningful in this module**: Undo/redo bugs that subtly lose child order, prefab overrides, or entity UIDs corrupt levels silently over hours of editing; automated round-trip assertions catch them immediately in CI!
  - **Prerequisite / seam needed**: `scene_loader` deterministic canonicalizer + headless `editor_state`.
  - **Feasibility**: `cheap experiment`
- **Crash-resilient journaled autosave in `cache://`**
  - **Concept**: Appends lightweight serialized command deltas (`reflection` diffs) to a rolling recovery journal in `cache://` so if a desktop crash or browser tab close happens mid-edit, reopening restores unsaved scene edits cleanly.
  - **Why meaningful in this module**: Aligns with ADR-009's philosophy ("preserve developer scene state") even across hard external kills or browser reloads.
  - **Prerequisite / seam needed**: `serialization` + `vfs` (`cache://`).
  - **Feasibility**: `defer (keep seam)`
- **Headless batch level-refactoring script runner**
  - **Concept**: Because `editor_state` has zero GUI dependencies (`ui_rml`-free!), tests or CLI scripts can load a scene, execute undoable batch commands (e.g., upgrade all `OldTree` prefabs or snap props to terrain), verify `reflection` invariants, and save deterministically without launching a window!
  - **Why meaningful in this module**: Makes automated level validation and AI-assisted scene editing safe and reviewable via `UndoHistory`.
  - **Prerequisite / seam needed**: Strict split between `editor_state` (headless logic) and `editor_panels`/`editor_viewport` (UI/3D views).
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Undo/Redo command architecture (Entity/Property reflection diffs vs custom per-feature commands)**
  - **Question**: How do `editor_panels`, `editor_viewport`, and future tools mutate the scene undoably?
  - **Candidate options**:
    - Option A: Small universal set of reflection/ECS commands (`SetPropertyCmd(EntityUid, TypeId, PropertyPath, old_val, new_val)` with merge key, `CreateEntitySubtreeCmd`, `DeleteEntitySubtreeCmd` capturing full serialized/snapshot subtree + parent/sibling index, `ReparentCmd`, `CompositeCmd`) invoked by all editor tools.
    - Option B: Ad-hoc custom command subclasses for every inspector widget and gizmo tool, or full-world brute-force JSON snapshot on every keystroke/drag!
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `editor_panels`, `editor_viewport`, `reflection`, `ecs`, `scene_loader`.
    - **Affected artifacts / data**: None on disk, but rewrites every edit path across UI and gizmos.
    - **Behavioral breakage**: Brute-force full-world snapshots choke on large levels during 60fps gizmo drags; ad-hoc bespoke commands easily break entity UID stability across delete+undo (`EntityUid` must restore identically so earlier selection/undo entries stay valid!).
  - **Containment seam (if any)**: Route *all* scene mutations through `editor_state::apply(Command)` (never let `editor_panels` or `editor_viewport` mutate `EditWorld` directly outside preview/undo transactions!), enforcing `EntityUid` preservation on subtree restore.
  - **Tentative pick**: Option A (universal `ReflectionDiff` + subtree snapshot `EditorCommand` set with explicit merge-key coalescing and `EntityUid` preservation).

- **Play-In-Editor (PIE) world separation (dual-world clone vs serialized reload)**
  - **Question**: When the user clicks Play in the editor, how is `EditWorld` protected from gameplay mutations (`physics`, `DestroyEntity`, scripts) and restored on Stop?
  - **Candidate options**:
    - Option A: Serialize or deep-clone `EditWorld` into a fresh `PlayWorld` (plus dedicated `PhysicsWorld` and `SceneTransforms` state!), pause/freeze `EditWorld` untouched, run `PlayWorld` on `simulation_clock()`, and simply destroy `PlayWorld` on Stop!
    - Option B: Simulate directly on `EditWorld` and reload the scene file from disk on Stop.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ecs` (`World` non-global design!), `physics`, `scene`, `rigging`, `audio`, `render_extract`, `editor_panels`, `editor_viewport`.
    - **Affected artifacts / data**: Unsaved edits in memory.
    - **Behavioral breakage**: Simulating on `EditWorld` forces saving dirty scenes to disk before Play or risks corrupting unsaved work; relies heavily on `ADR-007` ("no singletons, `World` passed by reference") so two worlds (`EditWorld` + `PlayWorld`) coexist cleanly!
  - **Containment seam (if any)**: Ensure every runtime system (`physics`, `scene`, `rigging`, `render_extract`, `game_framework`) accepts `ecs::World&` / `PhysicsWorld&` by reference (`ADR-007`), making dual-world PIE trivial and rock-solid!
  - **Tentative pick**: Option A (dual-world `EditWorld` + cloned `PlayWorld` destroyed cleanly on Stop).

- **Engine/Editor isolation boundary (`editor/` never leaks into `engine/`)**
  - **Question**: How do engine modules (`ecs`, `renderer`, `scene_loader`, `platform`) support editor workflows (close confirmation, selection outlines, reflection metadata, pause-on-focus-loss override) without shipping editor code into Game 1's 5–20 MB WASM release?
  - **Candidate options**:
    - Option A: Strictly zero editor includes or `#ifdef EDITOR` spaghetti inside `engine/*` (`platform.md`: "Engine modules contain no code that only the editor uses"); `editor_state` acts purely as an external app/host layer using engine config flags (`WindowConfig`, `RenderView` highlight list, `World` inspection).
    - Option B: Embed editor hooks (`is_editor_selected`, `on_editor_draw`) directly inside `engine/ecs` and `engine/renderer`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `CMakeLists.txt`, `platform`, `ecs`, `renderer`, `render_extract`, `scene_loader`, `editor/*`.
    - **Affected artifacts / data**: Release WASM binary size (`docs/constraints.md`) and clean LLM modding packs (`README.md`).
    - **Behavioral breakage**: Editor dependencies leaking into `engine/` blow up the 5–20 MB release WASM binary and pollute engine module contracts.
  - **Containment seam (if any)**: Keep `editor/` as a separate CMake target linking against `engine/` libraries and `cooker`, with `reflection` editor metadata stripped cleanly in release Game builds.
  - **Tentative pick**: Option A (strict one-way `editor/* -> engine/*` dependency; zero editor logic in `engine/`).
