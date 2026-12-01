# Module Draft: render_extract

Exploratory pre-contract draft (precedes `docs/modules/render_extract.md`).

- **Identity & placement**
  - **Proposed name**: `render_extract` (alternatives: `scene_extract`, `view_extract`, `render_sync`)
  - **Roadmap phase(s)**: `P5`, `P8`
  - **Scope**: Bridges `ecs` and `scene` to `renderer`: walks renderable ECS components (`MeshRenderer`, `CameraComponent`, `LightComponent`, `WaterPlane`, `SkinnedMesh`) and `scene` interpolated transforms, performs view/frustum culling or prepares cullable bounds, packs skinning/instance data, and emits batchable `RenderView` draw lists for `renderer`.
  - **Non-goals / boundaries**:
    - NOT `renderer` (does not create Diligent resources, shaders, or swapchains, and does not issue GPU draw calls)
    - NOT `ecs` (does not store entities or mutate simulation gameplay state during extraction)
    - NOT `scene` (consumes interpolated world transforms from `scene`; does not own `prev`/`curr`/teleport state)
    - NOT `rigging` (reads finalized bone matrix palettes computed by `rigging`; does not evaluate animation clips)
  - **Likely dependencies**: `common`, `math`, `ecs`, `scene`, `renderer`, `resource_loader`, optional `rigging` (skinning palette refs) and `gizmo` (optional culling/bounds visualization)
  - **Likely consumers**: `renderer`, `editor_viewport` (renders editor scene + selection highlights), `loading_screen` (optional minimal 3D or clean separation)

## 1. Typical features (baseline in popular game engines)
- **ECS-to-RenderList extraction (`extract_world(World&, SceneTransforms&, RenderView&)`)**
  - Reads active cameras, lights, sky/fog environment settings, and visible mesh components, translating resolved `AssetRef<Mesh>` / `AssetRef<Material>` handles into flat sortable `DrawItem` arrays
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 5 & Phase 8 automatic instancing)
    - **Web / headless note**: Pure CPU extraction; tested headlessly in `doctest` with `NullRenderer` asserting exact extracted draw items, material sorting keys, and instancing groups!
- **Per-view bounding-volume frustum culling**
  - Transforms local mesh `AABB`/`Sphere` by interpolated world matrix and culls against each camera `Frustum` (`math`) before emitting draw commands
    - **Game 1 relevance**: `required` (Phase 3/8 frame budget on Snapdragon 662)
    - **Web / headless note**: Must stay fast and allocation-free on single-threaded `wasm32`; supports multi-view (shadow pass + main camera + future portal camera).
- **Render layer / visibility mask filtering**
  - Bitmask filtering (`Default`, `Player`, `Water`, `EditorOnly`, `ShadowCaster`) per entity and per camera view
    - **Game 1 relevance**: `required` (editor gizmos/grids vs runtime view, shadow caster filtering, hidden-in-game editor markers)
    - **Web / headless note**: Simple `uint32_t` bitmask check during extraction.
- **Transient instance & skinning scratch packing**
  - Packs per-instance `mat4` transforms (plus custom per-instance shader float4 data like tint/dissolve) and active skeleton bone palettes into contiguous frame buffers passed to `renderer`
    - **Game 1 relevance**: `required` (automatic instancing & Phase 7 GPU skinning)
    - **Web / headless note**: Reuses per-frame scratch buffers (`memory` frame arena or persistent capacity-retained vectors) for zero steady-state GC/heap churn.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **LOD selection with hysteresis & screen-size coverage**
  - **What it is**: Computing projected screen-space bounding sphere radius per entity and selecting LOD0/1/2 from cooked `MeshAsset` LODs with small hysteresis margins to prevent popping.
  - **Where seen**: Unreal static mesh LOD system, Unity `LODGroup`.
  - **Value vs cost for archforge**: `resource_formats` / `cooker` already support generating LODs via `meshoptimizer`; screen-coverage LOD selection in `render_extract` is ~30 lines of math and pays off nicely on low-end mobile browsers.
  - **Status**: `prototype spike`
- **Temporal render-state decoupling (pipelined extraction snapshot)**
  - **What it is**: Double-buffering the extracted `RenderPacket` so simulation could tick on one thread while GPU submission runs on a render thread.
  - **Where seen**: Unreal `SceneView` / `RenderThread` command packet, Bevy `RenderWorld` `Extract` phase.
  - **Value vs cost for archforge**: Overkill for single-threaded `wasm32`, though keeping `extract()` emitting a self-contained `RenderFramePacket` preserves that multi-thread seam cleanly without extra runtime cost!
  - **Status**: `defer (keep seam)` (keep extraction strictly read-only into an output `RenderFramePacket`)

## 3. Unseen features (absent from popular engines, meaningful here)
- **Headless batching-efficiency regression tests in `doctest`**
  - **Concept**: Because `render_extract` outputs an inspectable `RenderFramePacket` (draw calls, instanced batch count, culled count, sorted keys) independently of Diligent, CI unit tests load a synthetic 1,000-prop scene and fail if batch fragmentation exceeds expected thresholds (e.g., verifying automatic instancing collapses 500 identical stylized trees into 1 instanced batch).
  - **Why meaningful in this module**: Performance on Adreno 610 WebGL2 hinges on draw-call instancing; catching batch regressions in headless `doctest` prevents subtle sorting/material-key mistakes before testing on a phone!
  - **Prerequisite / seam needed**: Clean `RenderFramePacket` inspection API + `NullRenderer`.
  - **Feasibility**: `cheap experiment`
- **Camera-relative world origin shifting inside extraction**
  - **Concept**: Subtracts the active camera's world position from extracted instance model matrices on CPU before packing `float32` GPU transforms (and shifts view matrix to origin), completely eliminating vertex jitter far from `(0,0,0)` while keeping `math::Transform` lightweight `float32` (or upgrading position later)!
  - **Why meaningful in this module**: Preserves crisp low-tier WebGL2 shader precision (`mediump`/`highp`) on open water/island expanses in Game 1 without needing `double` precision in shaders or `Transform`.
  - **Prerequisite / seam needed**: `renderer` view matrix convention + `render_extract` transform packing.
  - **Feasibility**: `cheap experiment`
- **Editor selection & highlight metadata injected via sidecar view filter**
  - **Concept**: Rather than polluting game `MeshRenderer` components with editor-only `selected` bools, `editor_viewport` passes an optional `HighlightSet` / `OverridePredicate` into `render_extract` to tag selected entities into an outline/highlight queue cleanly.
  - **Why meaningful in this module**: Enforces `platform.md`'s rule ("Engine modules contain no code that only the editor uses") cleanly across `ecs` and `renderer`.
  - **Prerequisite / seam needed**: Extensible view-extraction filter hook.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Read-only extraction contract & output `RenderFramePacket` ownership**
  - **Question**: Does `render_extract` push directly into `renderer` stateful globals during ECS iteration, OR strictly read from `ecs`/`scene`/`rigging` and write into an explicit `RenderFramePacket` passed to `renderer::render(packet)`?
  - **Candidate options**:
    - Option A: Pure read-only extraction producing a self-contained `RenderFramePacket` (multiple views/cameras, instance matrix buffer, bone buffer, lights, sky) handed to `renderer`.
    - Option B: Coupled loop where `ecs` system directly calls `renderer::draw_mesh(...)` per entity.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `renderer`, `ecs`, `editor_viewport`, `ui_rml`, `gizmo`, `rigging`, all headless tests.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Direct per-entity `draw_mesh` calls make automatic instancing, front-to-back opaque sorting, multi-camera/shadow-map culling, and headless batch testing nearly impossible to retrofit!
  - **Containment seam (if any)**: Keep `RenderFramePacket` as the explicit narrow waist between `render_extract` and `renderer`.
  - **Tentative pick**: Option A (read-only extraction into a `RenderFramePacket` consumed by `renderer`).

- **Renderable ECS component granularity (`MeshRenderer` + `Material` vs per-submesh entities)**
  - **Question**: When a cooked mesh has multiple submeshes/material slots, does one `ecs` entity hold a `MeshComponent` with a small material override list, OR must `scene_loader` spawn child entities per submesh?
  - **Candidate options**:
    - Option A: One `RenderMesh` component on the entity holding `AssetRef<Mesh>` + `small_vector<AssetRef<Material>>` (defaulting to the mesh's built-in material slots when empty) + cached local AABB + layer mask.
    - Option B: One material per mesh, splitting multi-material glTF nodes into separate child entities.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker`, `scene_loader`, `ecs`, `render_extract`, `editor_panels` (inspector), `rigging` (multi-material skinned character!).
    - **Affected artifacts / data**: All authored scenes, prefabs, and cooked glTF prefabs.
    - **Behavioral breakage**: Splitting skinned meshes into separate child entities duplicates `Skeleton`/bone-palette bindings or breaks single-entity culling bounds.
  - **Containment seam (if any)**: Keep submesh-to-material mapping inside `RenderMesh` component and resolve each submesh into a `DrawItem` during `render_extract`.
  - **Tentative pick**: Option A (`RenderMesh` component supporting submesh material slots cleanly).

- **Frustum culling ownership (`render_extract` vs `renderer`)**
  - **Question**: Does `render_extract` perform frustum culling per `RenderView` (main camera, shadow cascade, offscreen view) using `math::Frustum`, or extract all active renderables uncullled and leave culling to `renderer`?
  - **Candidate options**:
    - Option A: `render_extract` extracts active renderables once (or maintains a compact visible proxy array) and performs per-`RenderView` culling + sorting when building each `RenderViewPacket` inside `RenderFramePacket`.
    - Option B: `renderer` knows about world-space spatial bounds/BVHs and culls inside `renderer`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `renderer`, `render_extract`, `ecs` (spatial acceleration / dirty bounds), `gizmo` (culling freeze debug view!).
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Putting spatial scene culling inside `renderer` forces `renderer` to mirror world geometry/BVHs or forces `render_extract` to copy transforms of offscreen entities every frame!
  - **Containment seam (if any)**: Give `render_extract` ownership of world spatial bounds/BVH queries (if added later) and frustum culling per `RenderView`, keeping `renderer` purely focused on GPU passes and batch submission.
  - **Tentative pick**: Option A (`render_extract` performs per-view frustum culling + LOD selection into `RenderFramePacket`).
