# Module Draft: renderer

Exploratory pre-contract draft (precedes `docs/modules/renderer.md`).

- **Identity & placement**
  - **Proposed name**: `renderer` (alternatives: `gfx`, `render_pipeline`, `frame_renderer`)
  - **Roadmap phase(s)**: `P3`, `P8`
  - **Scope**: Core frame rendering and rendering registries on top of Diligent (encapsulated privately): device/tier selection (low WebGL2/GLES vs high WebGPU/Vulkan), GPU resource handles (meshes, textures, shaders, materials), camera and frustum culling, render queues, automatic mesh instancing, standard passes (opaque, transparent, post, UI), ordered post-process chain registry, shader-variant/material parameter blocks via reflection, desktop shader hot-reload hooks, null render backend, and context loss/restore reporting to `platform`.
  - **Non-goals / boundaries**:
    - NOT `platform` (does not own OS windows or canvas DOM; borrows `sdl_window()` / `canvas_selector()` to create its GPU context)
    - NOT `render_extract` (does not walk `ecs` or read `scene`; consumes submitted draw lists / render views)
    - NOT `cooker` (does not compile HLSL offline; loads pre-translated GLSL/WGSL/SPIR-V shaders or dev desktop HLSL)
    - NOT `gizmo` (optional debug overlay/shapes feed into `renderer`, not defined here)
  - **Likely dependencies**: `common`, `math`, `config`, `logging`, `reflection`, `platform`, `eventloop`, `resource_loader`, `resource_formats`, `DiligentCore` (private to `.cpp`)
  - **Likely consumers**: `render_extract`, `gizmo`, `ui_rml`, `editor_viewport`, `loading_screen`, optional stylized preset plugins (toon, water, bloom)

## 1. Typical features (baseline in popular game engines)
- **Graphics device, tier selection & swapchain lifecycle**
  - Create Diligent device/swapchain from `platform::Window`, select `Low` (WebGL2/GLES) vs `High` (WebGPU/Vulkan) tier at startup, resize swapchain on `WindowResized`, handle `GraphicsContextLost` / `GraphicsContextRestored`
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 3 & `platform.md` B30)
    - **Web / headless note**: Null backend creates no Diligent device (`NullRenderer`), validates draw submissions, and runs in headless Linux/Emscripten CI without GPU.
- **Mesh, texture, shader-variant & material parameter registries**
  - Creation/destruction via opaque handles (`MeshHandle`, `TextureHandle`, `MaterialHandle`, `ShaderHandle`), reflection-driven material uniform blocks, shader permutation keywords
    - **Game 1 relevance**: `required`
    - **Web / headless note**: Uniform layout must obey WebGL2 `std140` 16-byte packing rules cleanly; no runtime HLSL compiler shipped in release WASM.
- **Camera, frustum culling, sorting & automatic instancing**
  - View/projection setup, AABB/sphere frustum culling, state/depth sorting (opaque front-to-back, transparent back-to-front), automatic instancing of identical mesh+material batches into instance buffers
    - **Game 1 relevance**: `required` (Phase 3 exit demo & Phase 8 budget target)
    - **Web / headless note**: Critical on Snapdragon 662 / Adreno 610 WebGL2 where draw-call count dominates CPU frame time.
- **Modular render passes & ordered post-process chain registry**
  - Standard frame graph/pass list (`Shadow/Depth -> Opaque -> Water/Transparent -> PostProcess Chain -> UI/Gizmo`), plus registration API for stylized presets (toon, outlines, water, bloom, color grading, fog)
    - **Game 1 relevance**: `required` (Phase 8 Wind Waker-like look)
    - **Web / headless note**: Must minimize render-target switches and bandwidth on mobile tile-based GPUs (Adreno 610); heavy post passes scale down or skip on `Low` tier.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Single-source declarative render-pass & shader-variant budget analyzer**
  - **What it is**: Static/runtime pass inspector calculating exact render-target memory footprint, bandwidth, and permutation count per quality tier, warning when a registered post-process exceeds mobile tile-memory thresholds.
  - **Where seen**: Custom mobile AAA frame-graph profilers, Unreal RenderDoc/Insights plugins.
  - **Value vs cost for archforge**: Prevents accidentally adding three full-screen RGBA16F post passes that silently drop Adreno 610 from 60 fps to 15 fps.
  - **Status**: `prototype spike`
- **Multi-camera / portal-surface render target seam**
  - **What it is**: First-class `RenderView` descriptors supporting offscreen camera-to-texture passes (mirrors, portals, minimap, editor inspector preview).
  - **Where seen**: Unity URP multi-camera stacking / portal plugins, Godot `SubViewport`.
  - **Value vs cost for archforge**: Explicitly called out as a future-proofing seam in `_GLOBAL_ROADMAP.md` §5 ("Material model and frame structure not hardcoded to one camera/view").
  - **Status**: `defer (keep seam)` (keep `RenderView` non-global from day one)

## 3. Unseen features (absent from popular engines, meaningful here)
- **Built-in WebGL2 vs WebGPU/Vulkan visual & structural parity lockstep mode**
  - **Concept**: A test/CLI harness mode that executes the same `RenderView` + `DrawList` through the `NullRenderer` command recorder (asserting exact pass ordering, instancing batch counts, and uniform offsets) and on desktop runs side-by-side GLES/WebGL2 vs Vulkan golden-frame SSIM checks.
  - **Why meaningful in this module**: `_GLOBAL_ROADMAP.md` states "Game 1 must look correct on the low tier; high tier is a bonus"—without automated parity validation, high-tier changes frequently break WebGL2 silently.
  - **Prerequisite / seam needed**: Deterministic command capture in `NullRenderer` + `doctest`.
  - **Feasibility**: `cheap experiment`
- **Resilient WebGL context-loss GPU shadow descriptor replay**
  - **Concept**: Every live GPU resource (`Mesh`, `Texture`, `Material`, `Shader`) keeps lightweight rehydration metadata (or its source `AssetId` + last procedural descriptor) so when `platform` signals `GraphicsContextRestored` on mobile tab switch, `renderer` deterministically rebuilds pipelines/buffers without requiring gameplay or UI code to handle GPU loss!
  - **Why meaningful in this module**: Mobile browsers routinely discard WebGL contexts when backgrounded or showing portal video ads (`browser_games_portal`); most engines leave partial black meshes or require manual user reload.
  - **Prerequisite / seam needed**: `platform` context-loss events + `resource_loader` handle re-read seam.
  - **Feasibility**: `needs spike`
- **LLM-safe preset registration with compile-time reflection binding validation**
  - **Concept**: Custom stylized effects and materials register through a compact declarative struct (`MaterialSchema` from `reflection`); mismatched uniform sizes, missing WebGL2 fallback shaders, or invalid pass ordering are caught via `check` with actionable diagnostics before drawing.
  - **Why meaningful in this module**: Allows future mods or AI-generated visual effects to register safely through `renderer`'s public registry without touching Diligent internals.
  - **Prerequisite / seam needed**: `reflection` + `logging::check`.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Diligent isolation boundary & public GPU handle model**
  - **Question**: Are Diligent types (`IRenderDevice`, `IBuffer`, `ITexture`, `IPipelineState`) hidden completely behind `renderer` handles, or exposed to `ui_rml`, `gizmo`, and `editor_viewport`?
  - **Candidate options**:
    - Option A: Complete isolation (`ADR-003`): Diligent headers never appear in any public `renderer/*.h` header; callers use `renderer`'s `MeshHandle`, `TextureHandle`, `MaterialHandle`, `RenderView`, and a minimal `draw_ui_mesh` / `draw_debug_lines` submission API.
    - Option B: Expose Diligent `IRenderDevice*` / `IDeviceContext*` directly for `ui_rml` and `gizmo`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ui_rml`, `gizmo`, `editor_viewport`, `render_extract`, `loading_screen`, and every headless `doctest` suite (which would break or need Diligent mocks).
    - **Affected artifacts / data**: Module packs grow massive if Diligent headers leak into dependent module packs (breaking `docs/README.md` 25k token pack cap!).
    - **Behavioral breakage**: Null backend becomes nearly impossible to maintain cleanly if consumers issue raw Diligent calls.
  - **Containment seam (if any)**: Dedicated minimal submission APIs on `renderer` for dynamic 2D UI triangles (`ui_rml`) and line/shape batches (`gizmo`).
  - **Tentative pick**: Option A (100% private Diligent behind `renderer` handles and clean submission APIs).

- **Shader material parameter & vertex attribute binding convention**
  - **Question**: How do cooked meshes (`resource_formats`), shaders (`cooker`), and reflection-driven materials (`renderer`) agree on vertex stream slots, material uniform slots, and texture bindings across WebGL2 and Vulkan/WebGPU?
  - **Candidate options**:
    - Option A: Fixed canonical engine vertex attribute layout slots (Position, Normal, Tangent, UV0, Color, Joints/Weights) + fixed bind-group frequencies (PerFrame, PerPass, PerMaterial, PerInstance) enforced by `cooker` shader reflection and `renderer` PSO creation.
    - Option B: Arbitrary per-shader custom slot reflection remapped dynamically per draw call.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker` (shader + mesh compiler), `resource_formats`, `rigging` (skinning streams), `renderer` instancing/batching, `ui_rml`, `gizmo`.
    - **Affected artifacts / data**: Every cooked `.mesh`, compiled GLSL/WGSL/SPIR-V shader, and material asset file!
    - **Behavioral breakage**: Dynamic per-draw attribute remapping breaks WebGL2 instancing efficiency and causes huge PSO permutation explosion.
  - **Containment seam (if any)**: Define canonical `VertexAttributeSlot` and `BindFrequency` constants once in a tiny shared `renderer`/`resource_formats` contract header.
  - **Tentative pick**: Option A (canonical fixed attribute slots + 4-tier bind-group frequency convention compatible with WebGL2 UBOs and WebGPU/Vulkan bind groups).

- **Immediate draw-list submission vs retained render-world proxies**
  - **Question**: Does `render_extract` push transient `DrawItem` lists each frame, or maintain persistent `RenderObjectHandle` proxies inside `renderer` updated incrementally?
  - **Candidate options**:
    - Option A: Persistent `RenderScene` / `RenderView` or retained `RenderProxy` handles? Wait: compare Option A (frame-transient `DrawList` extracted from `ecs` + `scene` per view) vs Option B (retained `RenderWorld` proxies with explicit create/update/destroy).
    - Let's state both clearly: Option A = frame-transient `RenderQueue` / `DrawList` submitted per frame by `render_extract`; Option B = retained `RenderProxy` registry inside `renderer`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `render_extract`, `ecs`, `scene`, `editor_viewport` (picking/outlines), `rigging` (skinning matrices), `gizmo`.
    - **Affected artifacts / data**: None on disk, but fundamentally dictates memory allocation, culling ownership, and multi-view camera support.
    - **Behavioral breakage**: Retained proxies introduce stale-proxy sync bugs with ECS destruction; transient lists require fast per-frame extraction & sorting (easily bounded in singleplayer Game 1).
  - **Containment seam (if any)**: Wrap `RenderView` + `submit(RenderPacket)` cleanly inside `render_extract` -> `renderer` so neither `ecs` nor gameplay touches submission format directly.
  - **Tentative pick**: Option A (transient per-frame `RenderView` + `DrawCommand` batch submission, using `memory` frame arena / reusable vectors for zero steady-state allocations).

- **Multi-window / multi-view API vs single global renderer**
  - **Question**: Is `renderer` a process-wide free-function module (ADR-007) bound to one primary window, or a `Renderer` / `RenderSurface` class supporting multiple `platform::Window`s and offscreen views?
  - **Candidate options**:
    - Option A: `Renderer` / `RenderSurface` + `RenderView` objects passed by reference (or per-window swapchain handle), keeping `ADR-007` compatibility for multiple views/editor viewports.
    - Option B: Global singleton swapchain state.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `platform`, `editor_viewport`, `ui_rml`, `loading_screen`, multi-camera features (`_GLOBAL_ROADMAP.md` §5).
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Global single-camera assumptions block portal rendering, split-screen, offscreen thumbnails in the editor asset browser, and `platform` B26 ("Several `Window` objects may exist").
  - **Containment seam (if any)**: Pass `RenderTargetHandle` / `RenderView` explicitly to `render_frame(RenderView&)`.
  - **Tentative pick**: Option A (multi-view and multi-window-capable `RenderSurface` / `RenderView` API; default main surface created for the primary window).
