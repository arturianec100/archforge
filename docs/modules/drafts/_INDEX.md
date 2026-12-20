# Module Drafts Index

Proposed new modules derived from `docs/roadmap/_GLOBAL_ROADMAP.md`, scoped to match existing contract modules (`clock`, `eventloop`, `platform`: single cohesive responsibility, ~120-line contract doc, headless-testable where external dependencies exist).

| Module | Scope |
|---|---|
| `bundles` | [P2, P12] Packed and split archive format reader, `vfs` archive mount backend, chunk manifest, and background download with progress reporting. NOT VFS mount routing (`vfs`) or offline asset building (`cooker`). |
| `gizmo` | [P3, P6, P8, P10] Immediate-mode 3D/2D debug shapes (lines, boxes, spheres, frustums) and GPU/frame stats overlay shared by physics, scene, and editor. NOT production scene rendering (`renderer`). |
| `resource_formats` | [P4] Binary runtime schemas and decoders for cooked meshes, skeletons, animation clips, textures, and collision hulls, shared between offline cooker and runtime loaders. NOT VFS byte I/O (`vfs`) or glTF importing (`cooker`). |
| `resource_loader` | [P2, P4, P12] Async runtime asset loading via `vfs`, dependency resolution, handle-backed caching, desktop hot-reload notifications, and asset load-order logging (feeding P12 archive splitting). NOT `AssetId` definitions (`common`) or offline cooking (`cooker`). |
| `cooker` | [P4] Desktop-only offline CLI/library: glTF/glb import (`cgltf`/`tinygltf`), `meshoptimizer` (cache/overdraw, quantization, compression, LODs, collision hulls), texture compression, JSON-to-CBOR configs, dependency tracking, and incremental cooking. NOT runtime loading (`resource_loader`). |
| `scene_loader` | [P5] Scene and prefab serialization (JSON dev / CBOR release), sub-scene instancing, entity ID remapping, and async scene loading via `vfs` and `resource_loader`. NOT runtime ECS queries (`ecs`). |
| `render_extract` | [P5, P8] Extracts interpolated `scene` transforms, visibility bounds, and mesh/material references from `ecs` into batchable draw lists for `renderer`. NOT GPU draw submission (`renderer`). |
| `physics` | [P6] Jolt Physics integration in `eventloop` fixed-step (with null backend): rigid bodies, primitive/convex/cooked shapes, layers/filters, joints/constraints, forces/impulses, ray/shape/overlap queries, contact/trigger events, and physics debug draw. NOT character locomotion (`character_controller`). |
| `character_controller` | [P6, P11] Third-person physics character controller built on `physics`: slope limits, step-up, ground/wall detection, moving platforms, and body push impulses. NOT camera orbit/collision (`third_person_camera`) or player input mapping (`input`). |
| `rigging` | [P7] Skeletal clip playback, pose evaluation, blending/crossfades, simple state machine, GPU skinning matrix palettes, optional root motion, and animation timeline events. NOT generic property tweening (`tween`) or mesh rendering (`renderer`). |
| `tween` | [P7] Generic interpolation of any reflected property (UI, transforms, materials), easing curves, and timeline sequences driven by `clock` and `eventloop`. NOT skeletal pose blending (`rigging`). |
| `audio` | [P7] Audio playback over SDL3/SDL_mixer (with null backend): music, SFX, 3D positional attenuation, mixer buses/volumes, VFS audio streaming, and browser autoplay-unlock handling. NOT gameplay trigger rules (`game_framework`). |
| `ui_rml` | [P9] RmlUI integration (with null UI backend): rendering through `rml`, input routing from `input`, fonts, VFS documents/styles, element state updates, and standard widgets (buttons, sliders, inputs, tree view, docking panels). NOT reactive state (`observables`). |
| `editor_state` | [P10] In-engine editor mode host, play/stop scene snapshot and restore, command-based undo/redo (reflection property diffs), selection state, and cooker re-cook/hot-reload triggers. NOT UI panel widgets (`editor_panels`) or 3D manipulators (`editor_viewport`). |
| `editor_panels` | [P10] Editor UI panels on `ui_rml` and `observables`: scene hierarchy tree (create/delete/reparent/prefabs), reflection-driven property inspector with custom editors, and asset browser. NOT command undo/redo (`editor_state`). |
| `editor_viewport` | [P10] Editor 3D viewport controls: free-fly camera, entity picking, transform manipulators (translate/rotate/scale), and debug draw toggles. NOT runtime gameplay camera (`third_person_camera`). |
| `game_framework` | [P11] Thin gameplay behavior layer over `ecs` and `eventloop` coroutines: lifecycle hooks, scripted sequences, triggers/interactables, pickups, dialogue/message hooks, and checkpoints. NOT physics collision solver (`physics`). |
| `third_person_camera` | [P11] Third-person follow/orbit camera with physics collision avoidance, target framing, and smooth damping transitions. NOT low-level render camera projection/culling (`renderer`). |
| `savegame` | [P2, P11] Player progression save/load slots built on `reflection`, `serialization`, and `vfs` (`user://`), async persistence across browser reloads, and save migration hooks. NOT raw VFS transport (`vfs`) or project settings (`config`). |
| `loading_screen` | [P12] Pre-scene boot and loading screen aggregating progress across `bundles` chunk downloads and `resource_loader` preloads, plus browser context-loss/orientation overlay hooks. NOT portal ads or analytics (`browser_games_portal`). |
| `telemetry` | [P2, P12] Crash/error reporting hooks, runtime frame/memory/WASM-size budget counters, and asset-load telemetry export (for archive splitting). NOT stack trace capture (`diagnostics`) or text sinks (`logging`). |
| `profiler` | Draft exists: docs/modules/drafts/profiler.md. CPU zones, frame history, capture export; data only, panel UI elsewhere. NOT `telemetry`, NOT `diagnostics`. |

