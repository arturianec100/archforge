# Module Draft: gizmo

Exploratory pre-contract draft (precedes `docs/modules/gizmo.md`).

- **Identity & placement**
  - **Proposed name**: `gizmo` (alternatives: `debug_draw`, `gizmo_draw`, `debug_gfx`)
  - **Roadmap phase(s)**: `P3`, `P6`, `P8`, `P10`
  - **Scope**: Immediate-mode 3D/2D debug visualization primitives (lines, boxes, spheres, capsules, frustums, axes, 2D screen markers) and lightweight GPU/frame stats overlay shared by physics, scene, rendering, and editor.
  - **Non-goals / boundaries**:
    - NOT `renderer` (does not manage GPU pipelines or Diligent buffers itself; produces batched debug vertex/line data or calls `renderer`'s debug-pass hooks)
    - NOT `editor_viewport` (does not handle mouse picking, drag interaction state, or transform manipulator math; `editor_viewport` uses `gizmo` only to draw visual handles)
    - NOT `ui_rml` (does not build rich interactive widgets, only minimal crisp debug text/bars/graph overlays)
  - **Likely dependencies**: `common`, `math`, `clock`, `renderer`, optional `telemetry` (for frame/GPU stats feed)
  - **Likely consumers**: `physics`, `scene`, `character_controller`, `third_person_camera`, `renderer`, `editor_viewport`, `game_framework`

## 1. Typical features (baseline in popular game engines)
- **3D debug shape primitives**
  - `line`, `ray`, `aabb`, `obb`, `sphere`, `capsule`, `cone`, `frustum`, `axes`, `grid`, `circle/arc`, with color, optional depth-test toggle (`x_ray`), and duration
    - **Game 1 relevance**: `required` (Phase 3/6/10 exit verification for culling, Jolt colliders, and editor)
    - **Web / headless note**: Must cleanly no-op (or optionally record draw count/bounds for `doctest` verification) when `renderer` uses its Null backend.
- **2D screen-space overlay shapes & minimal stats HUD**
  - Screen-space lines/rects, FPS/frame-time graph, draw calls, instanced batch count, active entities, WASM heap / GPU memory summary
    - **Game 1 relevance**: `required` (Phase 8 mobile profiling on Snapdragon 662)
    - **Web / headless note**: Must work without needing RmlUI loaded so Phase 3/6/8 demos have stats before Phase 9 UI lands; stripped or disabled by default in release builds.
- **Channel / category filtering**
  - Toggleable visibility masks (`Physics`, `Culling`, `Nav/Camera`, `Editor`, `Gameplay`) controlled via `config` or editor toggles
    - **Game 1 relevance**: `nice-to-have` (keeps editor viewport usable when physics + culling + camera gizmos coexist)
    - **Web / headless note**: Zero runtime cost when category bit is off.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Screen-space constant-pixel-size anti-aliased gizmo lines & hit-buffer ID rendering**
  - **What it is**: Expanding lines/arcs in clip space for consistent thickness across HiDPI screens (`devicePixelRatio`) and optionally drawing gizmo IDs into an offscreen pick pass.
  - **Where seen**: Blender viewport overlays, Unity `Handles` / `Gizmos`, bespoke CAD/editor plugins.
  - **Value vs cost for archforge**: High value for `editor_viewport` polish on HiDPI Linux and browser editors, though basic 1px/line-quad drawing suffices first.
  - **Status**: `defer (keep seam)`
- **Time-scrubbable debug draw recording (frame replay buffer)**
  - **What it is**: Ring buffer storing debug draw commands per simulation/physics tick so developers can pause and step back 60 frames to inspect raycast misses or contact normals.
  - **Where seen**: Unreal Visual Logger, custom physics debugging plugins.
  - **Value vs cost for archforge**: Very useful when debugging `character_controller` collision edge cases; cheap if `gizmo` already records flat POD draw commands per frame.
  - **Status**: `prototype spike`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Dual-clock lifetime semantics (fixed-step vs rendered-frame persistence)**
  - **Concept**: Explicit clock/domain tagging on debug draws (`Frame` cleared after next render vs `FixedTick` surviving until next `on_fixed` step vs `Duration(clock&, duration)` ticking on `simulation_clock()` or `real_clock()`).
  - **Why meaningful in this module**: Without fixed-step persistence, Jolt physics debug draws (running inside `on_fixed`) either duplicate 3x on slow frames or flicker to nothing on fast 120Hz frames when `dt < fixed_step`!
  - **Prerequisite / seam needed**: `clock` + `eventloop` fixed-step hook awareness.
  - **Feasibility**: `cheap experiment`
- **Headless assertion query API (`gizmo::recorded_shapes()` in tests)**
  - **Concept**: Under `NullRenderer` / test mode, `gizmo` retains its generated primitive list in memory so `doctest` unit tests can assert "physics debug draw emitted 3 capsules and 1 contact normal" without needing a GPU or pixel readback.
  - **Why meaningful in this module**: Enables automated regression tests for `physics` debug draw, `renderer` frustum visualization, and `editor_viewport` manipulators in headless CI!
  - **Prerequisite / seam needed**: `renderer` Null backend or `gizmo` recording buffer toggle.
  - **Feasibility**: `cheap experiment`
- **Zero-WASM-bloat compile-time elimination (`ARF_GIZMO_ENABLED`)**
  - **Concept**: Inline zero-cost stub wrappers in release portal builds so debug draw calls inside `physics`, `camera_rig`, and `gameplay` compile away completely without `#ifdef` clutter across call sites.
  - **Why meaningful in this module**: Saves precious kilobytes of code and string literals in the 5–20 MB WASM release budget while keeping editor/dev builds full-featured.
  - **Prerequisite / seam needed**: Clean inline/constexpr guard macro or CMake target config.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Immediate-mode thread/timing contract (`on_fixed` vs `on_frame` accumulation and clearing)**
  - **Question**: When are queued debug primitives cleared, and may `physics` (`on_fixed`, which can run 0, 1, or N times per render frame) push debug shapes safely?
  - **Candidate options**:
    - Option A: Separate `Frame` queue (cleared right after render submission) and `FixedStep` queue (cleared at the start of the next fixed-step batch, so if 0 fixed steps run in a fast render frame, last physics step's debug shapes stay visible instead of flickering), plus explicit timed shapes.
    - Option B: Single global queue cleared every rendered frame.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `physics`, `character_controller`, `third_person_camera`, `renderer`, `editor_viewport`, `eventloop` integration.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Single-queue clearing causes violent debug-draw flicker whenever render FPS != `fixed_step()` (e.g., 120Hz monitors or 30fps mobile drops).
  - **Containment seam (if any)**: Add an optional `GizmoLifetime` / `GizmoScope` parameter defaulting to `Frame`, with explicit `FixedStep` scope used by `physics`.
  - **Tentative pick**: Option A (`Frame`, `FixedStep`, and `Duration` lifetimes managed natively by `gizmo`).

- **Renderer submission boundary (high-level `gizmo` -> `renderer` line/tri batch vs exposing raw GPU buffers)**
  - **Question**: Does `gizmo` emit flat CPU line/triangle batches through a dedicated `renderer` debug submission API, or manage its own Diligent vertex buffers/shaders?
  - **Candidate options**:
    - Option A: `gizmo` tessellates shapes into flat CPU line/triangle/text-quad arrays (depth-tested & overlay buckets) and hands spans to `renderer` during the debug/overlay pass.
    - Option B: `gizmo` owns Diligent shaders and GPU buffers directly.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `renderer`, `editor_viewport`, `physics`, `CMake` module dependencies.
    - **Affected artifacts / data**: Module packs grow significantly if `gizmo` pulls Diligent dependencies.
    - **Behavioral breakage**: Direct GPU state breaks `NullRenderer` headless testing and complicates WebGL2 context-loss recovery.
  - **Containment seam (if any)**: Keep `gizmo` purely geometry-producing on CPU (with fixed vertex structs) and hand rendering solely to `renderer`.
  - **Tentative pick**: Option A (CPU batch producer submitting through `renderer`).

- **Release stripping & side-effect-free call contract**
  - **Question**: Are `gizmo::draw_*` calls allowed to disappear completely in release WASM builds, or must callers rely on them executing arguments/always existing?
  - **Candidate options**:
    - Option A: `gizmo` APIs remain linkable no-ops (or compile-time guarded helpers) in release; callers must never place gameplay side effects inside `gizmo` calls.
    - Option B: Always compiled and allocated even in release portal builds.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `physics`, `renderer`, `gameplay`, `character_controller`, `third_person_camera`.
    - **Affected artifacts / data**: Release WASM binary size and per-frame mobile CPU time.
    - **Behavioral breakage**: If callers put state mutations inside debug draw calls or assume runtime stats overlay always compiles in, toggling release stripping breaks compilation or behavior.
  - **Containment seam (if any)**: Keep `telemetry` as the always-on lightweight counter source and let `gizmo` merely display those counters in dev/editor builds.
  - **Tentative pick**: Option A (strip rendering geometry in release portal builds while keeping call sites cleanly compilable with zero side effects).
