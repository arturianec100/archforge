# Module: renderer

Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.
Limit: 400 lines (docs/README.md, exception of 2026-12-24).

## Requirements (from the human)
- One API for all backends. Every backend goes through Diligent (C1, C2): confirmed.
- Three backend kinds: Null (tests and headless, desktop only), Compatibility (WebGL2 and widely supported extensions, desktop OpenGL), Advanced (WebGPU, Vulkan, D3D12; not needed for the first games): confirmed (F1, F2).
- Web ships as two builds, wasm-webgl2 and wasm-webgpu; the JS loader picks one. Web builds contain no Null backend: confirmed (F3).
- Desktop builds contain every compiled-in backend; the backend is chosen at runtime through a strategy: confirmed.
- Each 3D frame is a snapshot made by render_extract, independent of the world and scenes: confirmed (Costly 3).
- Several views and surfaces, passed explicitly: confirmed (Costly 4).
- Render targets are resources that a later pass or a shader element can read: confirmed.
- Shaders are compiled offline; the browser compiles none (ADR-015): accepted.
- Instance data has two transports, chosen by Capabilities: vertex attributes on Compatibility, a storage buffer indexed by instance index on Advanced. Advanced's choice is confirmed when Advanced starts: confirmed (Q1, 2026-12-19).
- Instance textures are bound per draw on every backend. Bindless is not decided: open (Q2).
- Argument blocks are bound per draw on every backend. Size limit render.arg_block_max_bytes = 512: confirmed (2026-12-24).
- UI pass: RmlUi clip (stencil), layers and element opacity are supported. Blur, drop shadow, colour matrix and mask image are not in v1: confirmed (2026-12-24).
- UI draws directly onto the output target. Intermediate targets exist only for layers that are begun: confirmed (2026-12-24).
- MSAA applies to UI layers only and is switchable (render.ui_msaa_samples). The base UI has no MSAA: confirmed (option A, 2026-12-24). Memory is bounded by the number of live layers (render.ui_max_layers). Layers are output-sized in v1: confirmed (2026-12-24).
- Colour follows ADR-030 as amended for the UI pass (see Decisions): confirmed (2026-12-24).
- Frame statistics for the profiler; GPU timers not required. Backends are compared with a threshold from config: confirmed (F4, F5, F9).

## Purpose
Device, surfaces, views, GPU resources, shader package loading, frame submission for 3D and UI, instance and argument data transport, colour composition, UI layers and element opacity, frame statistics.
It is NOT materials (module materials), NOT shader compilation (shader_gen), NOT world extraction (render_extract), NOT UI layout, paint or the RmlUi adapter (gui), NOT OS windows (platform), NOT debug shapes (gizmo submits through this API), NOT the profiler UI (profiler), NOT post-processing effects in v1 beyond element opacity.

## Public API
- `Renderer`: owns one device and one backend strategy, created from a config struct that names a `BackendKind`. Creation returns `expected<Renderer, RenderError>`.
- `BackendKind` (enum class): `Null`, `Compatibility`, `Advanced`.
- `Capabilities`: read-only flags and limits, fixed for the life of the Renderer: `InstancePath` (`Attributes` or `Buffer`), `instance_data_bytes` (64 on Compatibility: four vec4 values), `instance_texture_slots`, `ui_clip_stack` and `ui_layers` (bool), and optional features (indirect draw, compute, float colour targets). Callers read it before using an optional feature or writing instance data.
- `RenderSurface`: wraps one platform window (desktop, web) or an offscreen size. Owns its swapchain. Its output target is non-sRGB (B10).
- `RenderView`: camera matrices (math types), viewport, target and flags (linear 3D, has UI). Owned by the caller and passed by reference.
- Handles: `BufferHandle`, `TextureHandle`, `RenderTargetHandle`, `PipelineHandle`, `ShaderPackageHandle`. Their tags are declared in renderer's header. Created and destroyed through Renderer.
- `ShaderPackage`: versioned data loaded from res:// through vfs. Holds one payload per backend and a reflection table: names, bind frequency, vertex slots, the instance block layout, and the argument block layout with its 32-bit layout hash. Declared in `shader_package.h`, which has no Diligent types; shader_gen writes it.
- `InstanceData`: plain bytes of one 3D draw item, with the layout reference of its package. The caller fills the bytes; the renderer chooses how they reach the GPU.
- `ArgumentBlock`: part of a draw item. Holds the layout hash, the block bytes and up to four `TextureHandle` values, one per texture slot of the package.
- `FrameSnapshot`: built with a builder from 3D draw items (pipeline, mesh, bindings, instance data, argument block, bounds, pass kind, depth). Immutable after build.
- Frame calls on Renderer: `begin_frame(surface)`, `submit(snapshot, views)`, `submit_ui(surface, ui_list)`, `present(surface)`.
- `UiList`: built per frame by its producer (gui) through a builder. Holds an ordered list of `UiCommand` values and a transform table. Immutable after build.
- `UiCommand`, four kinds:
  - `Draw`: geometry (handle), texture (optional), shader (a `UiShader` built-in kind, or a custom ShaderPackage with its ArgumentBlock), translation, transform index, layer, clip level it tests, scissor (optional).
  - `ClipWrite`: operation (`Set`, `SetInverse`, `Intersect`), geometry, translation, transform index, layer, result clip level.
  - `BeginLayer`: layer id.
  - `CompositeLayer`: source layer id, destination layer id, opacity (float), blend (`Premultiplied` or `Replace`).
- `UiShader` (enum class): `Color`, `Texture`, `Gradient`.
- `UiLayerId`: small integer assigned by the producer for one UI list. 0 is the output target.
- `FrameStats`: 3D counts and CPU times per pass; UI command count, peak live layers, peak clip levels.
- `read_back(RenderTargetHandle)`: copies a target to CPU memory. For tests and tools only.
- `RenderError` (enum class): `NoBackendCompiledIn`, `DeviceCreationFailed`, `ShaderPackageMismatch`.

## Consumer summary
For agents of modules that build draw data or call the renderer: render_extract, shader_gen, materials, gui, gizmo, editor_viewport.
- Create one Renderer from config. Check `Capabilities` before using an optional feature or writing instance data (B3, B27).
- Build `FrameSnapshot` and `UiList` on any thread; they hold handles and plain data only (B4). Submit them on the loop thread (B22).
- 3D: instance data is given as bytes with a layout. The renderer picks the transport (B27). Items draw as one instanced call when pipeline, mesh and argument block match (B7).
- Limits: an argument block must be no larger than render.arg_block_max_bytes (B25); instance data must fit instance_data_bytes (B27). Violating items are not drawn.
- UI: submit one UI list per frame, between submit and present. Each command names its layer, clip level and scissor; nothing is inherited from the previous command (B31).
- Clip: ClipWrite creates a clip level; a Draw is drawn only where its named level is set; level 0 means no clip (B32).
- Layers: BeginLayer starts a layer and CompositeLayer ends it. At most render.ui_max_layers are live at once (B33, B34).
- UI draws after the 3D composition, onto the output target, with colours as gamma values (B35).
- A destroyed or stale handle reads as invalid (B13, B14). After GraphicsContextLost nothing draws until GraphicsContextRestored (B11).

## Threading model
Loop thread for every Renderer call in v1. `FrameSnapshot` and `UiList` are immutable after build and may be built on any thread. Diligent calls stay in backend files and run on the loop thread. Multithreaded command recording is later work and is not decided here. Agrees with docs/constraints.md (first games are single-threaded).

## Behavior rules
- B1: Creating a Renderer with a BackendKind that is not compiled into the build returns `NoBackendCompiledIn` and creates no device.
- B2: The Null backend has no GPU. It accepts every call, records the 3D and UI command lists per frame, and checks handles, bindings, argument layouts (against reflection) and the UI rules B31 to B36. Its Capabilities come from a profile, so both instance paths and both UI profiles (with and without ui_clip_stack and ui_layers) can be recorded without a GPU.
- B3: Capabilities are fixed for the life of a Renderer. A call to an optional feature the device lacks is a caller violation: check logs it and the call does nothing.
- B4: FrameSnapshot and UiList hold handles and copied plain data only. They never refer to ecs entities, scene objects or memory owned by others.
- B5: Passes run in this order each frame: opaque, transparent, composition, UI.
- B6: Opaque items sort front to back and transparent items back to front, by depth in their view.
- B7: Items in one view that share pipeline, mesh and argument block, and whose bindings differ only in instance data, draw as one instanced call on every backend. Merging does not change the image.
- B8: Culling against item bounds is done on the CPU. GPU culling (Advanced only) draws the same set of items as CPU culling.
- B9: A target written by a pass can be read by later passes in the same frame. Reading it before the pass that writes it is a caller violation.
- B10: The composition pass runs once per frame after the transparent pass. It encodes the linear 3D target to sRGB values in the shader and writes the output target. The output target is non-sRGB, so UI blending works on gamma values. A view without 3D skips it. (Changed 2026-12-24; ADR-030 amended, see Decisions.)
- B11: `GraphicsContextLost` is pushed by the renderer on desktop (device loss) and by platform on web (platform B31). No draw is made until `GraphicsContextRestored`. After restore, buffers and textures are rebuilt from their CPU copies, and render target contents are marked invalid.
- B12: CPU copies of buffers and textures are kept while config key `render.keep_cpu_copy` is on (default on).
- B13: Destroying a handle makes it invalid at once. Its GPU memory is freed after the last frame that used it has finished.
- B14: A stale or unknown handle reads as invalid. A create or read call with it returns empty, with no violation.
- B15: A `WindowResized` from platform recreates the surface's swapchain at the next begin_frame, at most once per frame. Layer targets are resized with the output at the same point.
- B16: FrameStats is filled every frame. CPU time comes from clock. It includes UI command count, peak live layers and peak clip levels. GPU time is not measured in v1.
- B17: A ShaderPackage is loaded from res:// through vfs. A version mismatch (ADR-027) or a missing payload for the active backend fails with `ShaderPackageMismatch`.
- B18: Desktop dev builds only: a changed package replaces its variants, and pipelines that use them are rebuilt at the next begin_frame. Release builds do not reload.
- B19: Views and surfaces are passed explicitly. No call sets a current view or surface.
- B20: `read_back` copies to CPU and stalls the GPU. It is not called in per-frame release paths.
- B21: Each platform window gives one RenderSurface. Several windows give several surfaces (platform B26).
- B22: Every Renderer call runs on the loop thread.
- B23: Compatibility and Advanced images must match within the threshold from config. This is checked by a tool, not by doctest, and includes the UI pass.
- B24: A draw item whose argument layout hash differs from its pipeline's package is a caller violation: check logs it and the item is not drawn.
- B25: An argument block larger than `render.arg_block_max_bytes` (512) is a caller violation at submit: check logs it and the item is not drawn.
- B26: Argument blocks are bound at the PerInstance frequency, one per draw item.
- B27: Instance data is written through the path that `Capabilities.InstancePath` names. Compatibility uses vertex attributes; Advanced uses a storage buffer indexed by the instance index. Instance data larger than `instance_data_bytes` is a caller violation at submit: check logs it and the item is not drawn.
- B28: Instance textures are bound per draw. More than `instance_texture_slots` is a caller violation at submit: check logs it and the item is not drawn.
- B29: The instance path and its limits are fixed for the life of a Renderer, as B3 states for all Capabilities.
- B30: The Null backend accepts either Compatibility or Advanced limits from its profile and records the instance data it would send through the chosen path.
- B31: Every UI command carries its complete state: layer, clip level it tests or writes, scissor (or none), transform index, texture, shader and translation. Nothing is inherited from the previous command. Commands execute in list order.
- B32: UI clip levels are stencil-based, 8 bits. `ClipWrite` with `Set` clears the layer's clip buffer to 0 and writes the result level inside the geometry. `SetInverse` clears to the result level and writes 0 inside the geometry. `Intersect` writes the result level inside the geometry where the parent level (result minus 1) is set. A `Draw` is drawn only where its named level is set; level 0 means no clip. More than 255 nested levels in one layer is a caller violation. Without `ui_clip_stack`, `ClipWrite` and any `Draw` with level above 0 are caller violations: check logs once, the command is not drawn.
- B33: UI layers. `BeginLayer` clears the layer to transparent. A layer is live from its `BeginLayer` until its `CompositeLayer`. At most `render.ui_max_layers` layers are live at once. A `BeginLayer` above that limit, or any `BeginLayer` without `ui_layers`, is a caller violation: check logs once, and the layer's commands are not drawn. A layer still live at the end of the list is a caller violation: logged once, and its target is released. Layer targets are output-sized in v1, pooled, and reused after their composite.
- B34: `CompositeLayer` blends the source layer onto the destination with the given opacity. Opacity outside [0, 1] is clamped with one logged check. `Premultiplied` blends with the "over" operator in gamma values; `Replace` copies. An element with opacity below 1 and children uses a layer composite. An element with opacity 1 uses no layer.
- B35: UI draws onto the output target after the composition pass. With no layer begun, no intermediate UI target exists. UI colours and layer contents are premultiplied gamma values; no sRGB decode or encode happens on UI paths.
- B36: `render.ui_msaa_samples` (0, 2 or 4) applies to layer targets only. The base UI draws onto the output without MSAA (decided 2026-12-24, option A). A multisampled layer is resolved when it is composited (default).

## Design rules
- The backend is a strategy: one internal interface, three implementations. A Diligent type appears only in backend files.
- Advanced is declared but not implemented in v1. Its Capabilities report every optional feature as absent until its backend exists.
- Build sets: wasm-webgl2 contains Compatibility; wasm-webgpu contains Advanced; desktop may contain Null, Compatibility and Advanced. Null is desktop only.
- Vertex attribute slots are fixed: Position 0, Normal 1, Tangent 2, Uv0 3, Color0 4, Joints0 5, Weights0 6. Per-instance attributes start at slot 8. The numbers live in one header with no Diligent types.
- Compatibility instance path: vec4 per-instance attributes at slots 8 to 11 (divisor 1). Four vec4 values make `instance_data_bytes` 64.
- Advanced instance path: one storage buffer of instance data per frame, indexed by the instance index times the vec4 count. The source of the index is internal to the backend.
- Shader access to instance data goes through one macro per target, generated by shader_gen. Templates never name attributes or buffers (shader_gen B26).
- Instance textures are bound per draw through one binding function in each backend. A bindless table on Advanced would replace that function only (Q2).
- Argument blocks: std140, 16-byte aligned, bound at PerInstance (B26). At most four texture slots per package, bound per draw.
- Bind frequencies are fixed: PerFrame, PerPass, PerMaterial, PerInstance. The mapping to Diligent is internal.
- Uniform blocks use std140 layout with 16-byte alignment on every backend.
- ShaderPackage has a versioned root (ADR-027). Payloads: GLSL ES 300 for Compatibility, SPIR-V for Advanced Vulkan. Other payloads are added with their backends, and ADR-015 is updated then.
- The linear 3D target is RGBA16F when the device has float colour targets (verify on Nokia 5.4). Otherwise RGB10A2 (verify). Otherwise RGBA8 linear, with a logged warning.
- The output target is non-sRGB. All UI targets, including layers, are non-sRGB RGBA8 premultiplied gamma values (verify that the web canvas format is non-sRGB). 3D textures marked sRGB are decoded when sampled. UI textures are sampled without sRGB decoding.
- Built-in UI shaders are ShaderPackages in `res://engine/ui/`: `Color`, `Texture`, `Gradient`. The gradient form (linear, radial, conic, repeating) is selected by the argument block. Custom element shaders (gui open item 1) use the same mechanism.
- Gradient argument block: up to 16 stops. Colours are 16 vec4 values (256 bytes). Positions are packed four per vec4 (64 bytes). With the remaining fields it is about 370 bytes, under the 512 limit.
- Transform table: per UI list, matrices are deduplicated. Index 0 is the identity.
- Blend modes `Premultiplied` and `Replace` mirror RmlUi's BlendMode. Which of them v1 needs is verify (libs/rmlui.md).
- Layer targets are output-sized in v1. The pool is keyed by size and format and reallocated on output resize.
- Scissor is a window-space rectangle per command. Rounded and arbitrary clips use the stencil levels of B32.
- MSAA is off in 3D in v1.
- Config keys: `render.ui_msaa_samples` (0, 2 or 4; default 0 on web, 2 on desktop); `render.ui_max_layers` (default 4); `render.arg_block_max_bytes` (512); `render.keep_cpu_copy` (default on).
- Blur, drop shadow, colour matrix and mask image are not UI command kinds in v1.
- Resource names are kept in debug builds only.
- Flags are named values; no integer literal masks.
- Integer types come from numtypes.h (ADR-012).

## User messages
None.

## Test strategy
Tests use doctest (ADR-010) in tests/renderer_test.cpp. Fakes: the Null backend (B2) for everything, with a profile for each instance path and each UI profile; an in-memory vfs fake that serves fixture packages with dummy payloads; a clock fake for CPU times. Doctest checks:
- The same snapshot gives the same Null command list twice (B2, B7).
- 100 items with one pipeline, one mesh and one argument block give one instanced call; recorded items equal the input (B7). Items with different argument blocks are not merged (B7).
- Pass order: opaque, transparent, composition, UI; sort order (B5, B6). Composition is recorded once per frame (B10).
- A stale handle reads empty (B14). A destroyed handle's memory is released after the frame count the Null backend reports (B13).
- Context loss: draws are refused until restore, resources are rebuilt, targets are marked invalid (B11).
- Package version mismatch and missing payload (B17).
- UI list recorded in order with its fields unchanged (B31).
- Clip: Set, SetInverse, Intersect and Draw levels recorded; more than 255 levels rejected; a profile without `ui_clip_stack` rejects clip commands with one log (B32, B3).
- Layers: begin and composite balance; a BeginLayer above `ui_max_layers` is not drawn and logs once; a layer left live at list end is logged and released (B33). Peak live layers equal FrameStats (B16).
- Opacity clamp with one log; composite recorded once per CompositeLayer (B34).
- No layer begun: no intermediate UI target in the recording (B35). The base UI has no MSAA in the recording; layers carry the MSAA samples of config (B36).
- Argument blocks: 512 bytes accepted, 513 not drawn with one log (B25). The gradient block golden size is at most 512 (shader_gen fixture).
- Argument layout hash mismatch is not drawn (B24). Argument blocks bound at PerInstance (B26).
- Instance data goes through the attribute path under the Compatibility profile and the buffer path under the Advanced profile (B27, B30). Data over `instance_data_bytes`, and instance textures over `instance_texture_slots`, are not drawn and log once each (B27, B28).
- Capabilities do not change within one Renderer, under either profile (B29).
- An optional call with its capability false records nothing and logs one check (B3).
- Two surfaces keep no shared view (B19).
Not in doctest: image correctness per backend (B23), the look of MSAA on layers (B36), measurements on Nokia 5.4 and desktop, GPU behaviour. These are checked with the comparison tool and by hand.

## Decisions
- Global ADRs followed: ADR-014 (Diligent for web and desktop), ADR-015 (HLSL through DXC), ADR-003, ADR-007, ADR-009, ADR-012, ADR-020, ADR-025, ADR-026, ADR-027.
- ADR-030 (colour pipeline) is amended, decided 2026-12-24. Rule text in docs/decisions.md: the output target is non-sRGB; composition encodes the 3D target in its shader; UI draws after composition onto the output, with no separate gamma target and no blend at composition time (B10, B35). Reasons in docs/decisions-why.md.
- Base UI MSAA (B36): decided 2026-12-24, option A. No MSAA on the base UI; MSAA only on layers, switchable by render.ui_msaa_samples.
- Library: docs/libs/diligent.md.
- Module decisions (2026-12-24, no ADR): the UI pass lives inside renderer, not in a second module; effects in v1 are element opacity only; layers are output-sized with a live-count limit; `instance_data_bytes` on Compatibility is 64 (corrected from 16); a multisampled layer is resolved when composited.
- Still verify: web canvas format is non-sRGB; RGBA16F on Nokia 5.4; blend modes v1 needs (libs/rmlui.md).
- Outside v1: Advanced backend code, Windows backends, GPU timers, bindless instance textures (Q2), blur, drop shadow, colour matrix, mask image, layers smaller than the output, MSAA in 3D, tone mapping.
