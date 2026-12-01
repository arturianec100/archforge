# Module Draft: editor_panels

Exploratory pre-contract draft (precedes `docs/modules/editor_panels.md`).

- **Identity & placement**
  - **Proposed name**: `editor_panels` (alternatives: `inspector`, `editor_ui`, `scene_panels`)
  - **Roadmap phase(s)**: `P10`
  - **Scope**: In-engine editor UI panels built on `ui_rml` and `observables`: scene hierarchy tree view (create, delete, duplicate, drag-reparent, prefab badges/actions), reflection-driven property inspector with custom field drawers, asset browser with `cooker` status/re-cook actions, and toolbar/console/stats views.
  - **Non-goals / boundaries**:
    - NOT `editor_state` (does not own undo/redo history, PIE snapshot lifecycle, or selection state; dispatches commands to `editor_state`)
    - NOT `ui_rml` (does not implement low-level RmlUI DOM patching, fonts, or generic docking/tree primitives; consumes them)
    - NOT `editor_viewport` (embeds the viewport panel frame/toolbar, not 3D picking or gizmo manipulation)
  - **Likely dependencies**: `common`, `reflection`, `ecs`, `observables`, `ui_rml`, `editor_state`, `resource_loader`, `scene_loader`, `vfs`, optional `telemetry` / `logging` (for console log panel)
  - **Likely consumers**: `editor/main.cpp` (top-level editor shell)

## 1. Typical features (baseline in popular game engines)
- **Scene hierarchy tree panel**
  - Hierarchical display of `ecs` entities and `Children` order, search/filter box, visibility/lock toggles, context menu (create empty/primitive, duplicate, delete, save as prefab), drag-and-drop reparenting and sibling reordering, prefab override visual indicators
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 10 exit: scene tree)
    - **Web / headless note**: Built over `ui_rml`'s VDOM/tree widget and `NullUiBackend`, allowing structural panel tests in `doctest` without GPU!
- **Reflection-driven property inspector**
  - Inspect selected entity's name, `EntityUid`, tag, and reflected components; auto-generate editors from `reflection` metadata (`Range` sliders, `ReadOnly` labels, `Tooltip` hover text, `Hidden`, enums, `vec3`/`quat` Euler display, nested structs, vectors, `AssetId` picker, `EntityRef` picker), plus "Add/Remove Component" menu
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 10 exit: reflection-driven inspector)
    - **Web / headless note**: Must respect `editor_state` preview-vs-commit transactions during slider drags so dragging doesn't flood Undo with 100 entries!
- **Asset browser & `cooker` re-cook integration**
  - Tree/grid view of project `res://` & source assets, filter by asset kind (`Mesh`, `Texture`, `Prefab`, `Scene`, `Audio`), live re-cook indicator/button, drag-and-drop asset onto inspector `AssetId` slots or viewport
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 10: asset browser hooked to cooker)
    - **Web / headless note**: Desktop shows live source + cooked assets; web editor mode hides desktop-only `cooker` buttons gracefully.
- **Toolbar, Console Log & Play/Save controls**
  - Play / Pause / Step / Stop buttons, Save / Load JSON scene dialogs, Undo / Redo buttons with description tooltips, and searchable `logging` console capturing `check` contract violations (`ADR-009`)
    - **Game 1 relevance**: `required` (`ADR-009` specifically explains violations must reach the editor log!)
    - **Web / headless note**: Zero platform dialog blockers in tests; editor modal dialogs rendered via `ui_rml` (e.g., `platform.md` B25 unsaved-changes dialog on close).

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Custom attribute-driven inspector drawers & multi-object simultaneous editing**
  - **What it is**: Selecting 12 trees at once and displaying shared vs `"—"` mixed values in the inspector, editing only the modified field across all 12 via a single `CompositeCmd`, plus pluggable custom drawers (color wheel, gradient ramp for toon shading, easing curve editor).
  - **Where seen**: Unity `CustomPropertyDrawer` + multi-object `SerializedObject`, Unreal Detail Customization.
  - **Value vs cost for archforge**: Multi-select property editing and toon-ramp/color-picker drawers save huge amounts of repetitive level-building time in Phase 13; easy to add if `InspectorDrawer` takes `span<EntityUid>`.
  - **Status**: `prototype spike`
- **Live memory / bundle-budget lens inside Asset Browser**
  - **What it is**: Displaying each asset's cooked byte size, brotli-estimated download weight, and assigned `bundles` chunk (`intro`, `level1`) directly on asset browser cards.
  - **Where seen**: Custom mobile/Switch Unity Addressables Analyzers.
  - **Value vs cost for archforge**: Surfaces Phase 12 download budgets directly to artists/designers while building levels in Phase 10/13!
  - **Status**: `prototype spike`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Live `check` Violation Jump-to-Entity Inspector Link (`ADR-009` Loop)**
  - **Concept**: When a runtime or play-mode `check` failure logs with an entity/asset context in the Editor Console panel, clicking the log row automatically highlights that exact entity in the Scene Tree, focuses `editor_viewport` on it, or opens the failing asset in the Inspector!
  - **Why meaningful in this module**: Directly closes the loop on `ADR-009`'s rationale ("A log entry keeps the state and shows the place in the editor log")—turning non-crashing contract violations into instant navigable fixes.
  - **Prerequisite / seam needed**: Structured context tags (`EntityUid`, `AssetId`) on `logging` sinks + `editor_state` selection API.
  - **Feasibility**: `cheap experiment`
- **Automated headless Inspector coverage test across ALL reflected components**
  - **Concept**: A `doctest` test iterating every component registered in `reflection`, mounting the Inspector panel with `NullUiBackend`, verifying that every component renders valid widgets with zero unsupported-type fallbacks, and exercising simulated edit -> `Undo` round-trips!
  - **Why meaningful in this module**: Guarantees no new engine/gameplay component is ever accidentally missing inspector support or broken on undo before a human opens the editor.
  - **Prerequisite / seam needed**: `reflection` registry enumeration + `ui_rml` `NullUiBackend`.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Slider / drag-edit commit vs live-preview transaction boundary**
  - **Question**: When the user drags a float slider, color picker, or Euler angle box in the Inspector, does `editor_panels` mutate `EditWorld` immediately on every mouse-move frame (so the 3D viewport updates live), and how does that interact with `editor_state` undo history?
  - **Candidate options**:
    - Option A: Two-phase `EditSession` (`begin_preview(entity, path)` -> `update_preview(val)` every frame without pushing Undo -> `commit_preview()` pushes ONE `SetPropertyCmd(initial_val, final_val)` on release, or `cancel_preview()` reverts on Escape!).
    - Option B: Mutate `EditWorld` directly via undo commands on every pixel of drag relying solely on time-based coalescing, OR defer visual update until mouse release.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `editor_state`, `editor_panels` (every widget drawer), `editor_viewport` (gizmo drags follow the exact same rule!), `ui_rml` slider/drag controls.
    - **Affected artifacts / data**: None on disk, but fundamentally breaks UX (either deferred non-live sliders or flooded undo stacks / stale preview state if Escape or Ctrl+Z happens mid-drag!).
    - **Behavioral breakage**: Without explicit `begin/update/commit/cancel` transaction semantics on widgets, pressing Escape mid-drag leaves dirty mutated values, and Play/Save during active focus loses uncommitted text-field edits!
  - **Containment seam (if any)**: Standardize `begin_edit` / `preview_edit` / `commit_edit` / `cancel_edit` on `editor_state` and bind every `editor_panels` input widget to that helper.
  - **Tentative pick**: Option A (explicit `begin/preview/commit/cancel` edit transaction protocol shared by `editor_panels` and `editor_viewport`).

- **Custom Property Drawer extension mechanism (per-type & per-attribute registration)**
  - **Question**: How do domain-specific types (`math::quat` displayed as YXZ degrees, `AssetId` with asset-kind filter, `Color`, `AnimGraph`, `CollisionLayer`) override the default generic struct inspector?
  - **Candidate options**:
    - Option A: Explicit `PropertyDrawerRegistry` keyed by `reflection::TypeId` or custom `EditorAttribute` name, completely external to `engine/` modules (engine modules only attach plain `reflection` metadata attributes like `Range`, `Color`, `AssetKind` without knowing `editor_panels` exists!).
    - Option B: Hardcode `if (type == ...)` inside `editor_panels` for every type or put `draw_inspector()` virtual methods on engine components.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `reflection`, `editor_panels`, `math`, `ecs`, `renderer`, `physics`, `game_framework`.
    - **Affected artifacts / data**: Module pack sizes and dependency DAG (`engine/` must NEVER depend on `editor/`!).
    - **Behavioral breakage**: Putting inspector draw logic on engine components violates `platform.md`'s rule and pulls editor UI code into release Game 1 WASM!
  - **Containment seam (if any)**: Keep `reflection` attributes strictly passive data (`Range`, `ReadOnly`, `Hidden`, `Tooltip`, `Hint("Color")`), and look up `PropertyDrawer` functions inside `editor_panels`.
  - **Tentative pick**: Option A (external `PropertyDrawerRegistry` inside `editor_panels` driven by passive `reflection` metadata).

- **Inspector refresh model (frame-polling vs `observables` reactive invalidation)**
  - **Question**: When `Play` mode runs, or an undo/gizmo drag moves an entity, how does the Inspector stay synced without burning CPU regenerating DOM trees 60 times per second?
  - **Candidate options**:
    - Option A: Subscribe Inspector structure (component list, tree hierarchy) reactively to `editor_state` `observables` / `ecs` structural version counters, and update visible scalar widget values cleanly via lightweight binding ticks or dirty marks (zero DOM rebuilds while dragging gizmos or inspecting idle entities!).
    - Option B: Rebuild the entire Inspector RmlUI DOM tree every frame (`Immediate Mode` style over a retained DOM!).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ui_rml`, `editor_panels`, `observables`.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Rebuilding retained RmlUI DOM elements every frame destroys text-cursor focus, kills keyboard editing inside fields, and ruins framerate!
  - **Containment seam (if any)**: Stable keyed `ui_rml` VDOM nodes + field-value binding slots decoupled from structural hierarchy rebuilds.
  - **Tentative pick**: Option A (structural reactive sync on entity/component changes + lightweight value binding updates preserving input focus).
