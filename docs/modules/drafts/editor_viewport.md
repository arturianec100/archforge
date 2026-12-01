# Module Draft: editor_viewport

Exploratory pre-contract draft (precedes `docs/modules/editor_viewport.md`).

- **Identity & placement**
  - **Proposed name**: `editor_viewport` (alternatives: `viewport`, `gizmos`, `editor_3d`)
  - **Roadmap phase(s)**: `P10`
  - **Scope**: Editor 3D viewport interaction and rendering integration: free-fly / orbit-selected camera navigation, 3D entity picking, interactive transform manipulators (translate, rotate, scale in local/world space with grid snapping), viewport debug-draw toggles (`gizmo` channels), and viewport bounds/camera framing.
  - **Non-goals / boundaries**:
    - NOT `third_person_camera` (does not drive player gameplay camera collision or follow lag)
    - NOT `gizmo` (uses `gizmo` to draw manipulator axes/arcs/grids and debug shapes; does not implement line rasterization)
    - NOT `editor_state` (dispatches transform edit transactions to `editor_state`; does not own UndoHistory)
    - NOT `editor_panels` (renders inside a viewport rect provided by `editor_panels`/`ui_rml`; does not build tree views or inspector forms)
  - **Likely dependencies**: `common`, `math`, `clock`, `input`, `ecs`, `scene`, `renderer`, `render_extract`, `gizmo`, `editor_state`, optional `physics` (raycast/snap-to-surface) and `ui_rml` (viewport rect/focus)
  - **Likely consumers**: `editor/main.cpp`, `editor_panels` (viewport dock container & toolbar toggles)

## 1. Typical features (baseline in popular game engines)
- **Free-fly & orbit-focus editor camera (`EditorCamera`)**
  - Right-drag look + WASD/QE fly with scroll-wheel speed adjustment, middle-drag pan, `F` key smooth focus onto selected entity bounds, driven by `real_clock()` / `presentation_clock()` so navigation keeps working while `simulation_clock()` is paused!
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 10: free camera in viewport)
    - **Web / headless note**: Tested headlessly via `math` camera projection/unprojection & simulated `input` events in `doctest` (no GPU needed).
- **3D entity picking (click & marquee/sub-selection)**
  - Unproject pointer `(x, y)` inside the viewport sub-rect to a world `Ray`, intersect selectable `ecs` mesh bounds / triangles (or physics shapes), cycle overlapping hits on repeat click, update `editor_state` selection
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 10: selection/picking)
    - **Web / headless note**: CPU ray-AABB / ray-mesh picking runs deterministically under `NullRenderer` in `doctest` with zero GPU pipeline stalls!
- **Interactive 3D transform manipulators (`Translate`, `Rotate`, `Scale`)**
  - Axis, plane, and screen-space handles rendered via `gizmo`, local vs world orientation toggle, snap-to-grid increments, multi-selection pivot transform, and `editor_state` `begin/preview/commit/cancel` undo integration
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 10: transform gizmos)
    - **Web / headless note**: Manipulator ray-plane/ray-axis intersection math lives purely on CPU (`math`), fully unit-testable in headless `doctest`.
- **Debug draw channel toggles & render mode switches**
  - Toolbar/state switches controlling `gizmo` channel masks (`Physics`, `CameraFrustums`, `Lights`, `Grid`, `Wireframe/Bounds`) and toggling scene vs game-camera preview
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 10: debug draw toggles)
    - **Web / headless note**: Plain bitmask passed to `gizmo` and `render_extract`.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Surface-normal drop & physics-raycast placement snapping (`Ctrl+Drag`)**
  - **What it is**: Dragging a prop/prefab from the asset browser or moving it with a modifier key raycasts against world geometry/colliders and snaps position + aligns up-vector to the hit normal.
  - **Where seen**: Unreal End-key / Surface Snapping, Unity `Shift+Ctrl` Vertex/Collider Snap, Godot Drop-to-Floor.
  - **Value vs cost for archforge**: Huge level-design time saver when scattering rocks, trees, and chests across stylized terrain in Game 1; trivial to implement over `physics::raycast` or mesh ray intersection!
  - **Status**: `prototype spike`
- **Multi-viewport split / Picture-in-Picture active game camera preview**
  - **What it is**: Displaying a small corner preview of the selected `CameraComponent` (`third_person_camera`) while editing lighting/props in the main free-fly viewport.
  - **Where seen**: Unity Camera Preview overlay, Unreal Camera Pilot / PiP.
  - **Value vs cost for archforge**: Validates `renderer`'s multi-view `RenderView` future seam (§5 of roadmap) early at very low cost!
  - **Status**: `defer (keep seam)`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Zero-GPU headless manipulator & picking test suite (`doctest`)**
  - **Concept**: Scripts synthetic pointer sequences (`move -> down -> drag -> release`, or `drag -> Escape`) against a `World` + `EditorCamera` + `EditorState`, asserting exact picked `EntityUid`, snapped delta transforms, and clean `UndoHistory` reversal in milliseconds without opening an SDL window or Diligent device!
  - **Why meaningful in this module**: Gizmo math bugs (gimbal lock, inverted drag behind camera, DPI coordinate mismatch, broken undo on Escape) are notoriously tedious to catch manually; headless testing proves every manipulator axis mathematically.
  - **Prerequisite / seam needed**: Clean separation between viewport interaction/math (`editor_viewport`) and rendering (`gizmo` / `renderer`).
  - **Feasibility**: `cheap experiment`
- **Mobile/WebGL2-safe "No GPU Readback" guaranteed picking contract**
  - **Concept**: Never relies on `glReadPixels` / GPU ID-buffer stalls (which freeze WebGL2 and fail under `NullRenderer`), using CPU spatial bounds + optional `CookedMesh` triangle/BVH ray intersection (using `bvh` submodule already present in `thirdparty/bvh`!) for exact sub-pixel picking at < 0.1 ms!
  - **Why meaningful in this module**: Notice `thirdparty/bvh` is already in this repository! Using CPU `bvh` ray-triangle tests gives exact polygon picking with zero GPU sync stalls and full headless CI testability.
  - **Prerequisite / seam needed**: Mesh triangle/bounds access or `bvh` helper on cooked/loaded mesh CPU data (editor builds only).
  - **Feasibility**: `prototype spike`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Viewport rendering model (offscreen `RenderTarget` embedded in `ui_rml` vs direct swapchain sub-viewport scissor)**
  - **Question**: How is the 3D scene composed alongside docked `editor_panels`? Does `renderer` draw the 3D scene into an offscreen color/depth `TextureHandle` displayed inside a `ui_rml` panel, OR render directly to a sub-rectangle of the main window swapchain behind transparent UI?
  - **Candidate options**:
    - Option A: Render the editor 3D `RenderView` into an offscreen `RenderTarget` texture sized to the docked viewport rect and display it inside `ui_rml` (or render into main swapchain sub-viewport `ViewportRect` before the `ui_rml` pass if offscreen RTs add overhead—keeping `ViewportRect` and coordinate mapping unified behind `ViewportSurface`).
    - Option B: Hardcode full-window 3D rendering assuming UI always floats transparently on top.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `renderer`, `ui_rml` (docking panel layout + mouse-hit regions), `editor_panels`, `editor_viewport` (pointer unprojection math!).
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Full-window assumptions break when docking panels resize/overlap the viewport, or when supporting multiple editor viewports/camera previews (`_GLOBAL_ROADMAP.md` §5).
  - **Containment seam (if any)**: Give `renderer::RenderView` an explicit `RenderTarget` + pixel `ViewportRect` from day one, and route all pointer picking through `viewport_to_ray(local_dp_pos, viewport_rect)`.
  - **Tentative pick**: Option A (offscreen `RenderTarget` texture or explicit sub-viewport `RenderView` rect owned cleanly via `renderer::RenderView`, keeping `editor_viewport` agnostic of swapchain vs RT backing).

- **3D picking data source (CPU bounds/`bvh` vs GPU color-ID readback)**
  - **Question**: How does clicking inside the 3D viewport determine which entity was hit?
  - **Candidate options**:
    - Option A: Pure CPU `math::Ray` intersection against entity world AABBs (narrow-phase against mesh triangles / `bvh` in editor builds, plus gizmo handle ray tests).
    - Option B: Render an extra GPU entity-ID pass and call synchronous `ReadPixels` on click.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `renderer` (extra ID shader & attachment formats), `resource_loader` (whether editor builds retain CPU vertex positions after GPU upload!), `editor_viewport`, headless tests.
    - **Affected artifacts / data**: Every material/shader if an extra ID pass is required across all shader variants (`cooker`).
    - **Behavioral breakage**: GPU `ReadPixels` breaks `NullRenderer` headless testing and causes multi-frame WebGL2 stalls; CPU triangle picking requires retaining (or re-reading) CPU mesh vertex/index buffers in editor mode (`resource_loader` editor retention policy!).
  - **Containment seam (if any)**: Retain lightweight CPU pos/index arrays (or BVH) in `resource_loader` *only* in editor/cooker builds behind a `PickableGeometry` interface; keep GPU shaders completely untouched!
  - **Tentative pick**: Option A (CPU ray-AABB + CPU mesh/BVH narrow-phase in editor builds — zero shader overhead and 100% headless-testable).

- **Gizmo space, pivot & `scene` teleport interaction during drag**
  - **Question**: When dragging a transform gizmo on an entity (including parented children or physics bodies), how do world/local space edits sync with `ecs` hierarchy, `scene` interpolation, and `physics`?
  - **Candidate options**:
    - Option A: Manipulator updates the entity's local `math::Transform` through `editor_state`'s `begin/preview/commit` transaction (solving world-space gizmo deltas back into parent-local space via inverse parent world matrix), calls `scene::teleport` so there is zero interpolation blur while dragging, and syncs kinematic/static physics shapes immediately on preview/commit.
    - Option B: Mutate world matrices directly without solving back to local `Transform` or notifying `scene`/`physics`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ecs`, `scene`, `physics`, `editor_state`, `editor_viewport`.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Mutating world matrices directly fights `ecs` hierarchy sync on the very next frame for any parented child entity, and skipping `physics` body reposition leaves invisible colliders behind when moving static props during Play-mode inspection!
  - **Containment seam (if any)**: Always edit `LocalTransform` via parent-inverse conversion inside `editor_viewport` -> `editor_state` preview command, triggering `scene::teleport` and `physics` transform sync hooks.
  - **Tentative pick**: Option A (parent-local `Transform` resolution + `scene::teleport` + physics sync via `editor_state` transactions).
