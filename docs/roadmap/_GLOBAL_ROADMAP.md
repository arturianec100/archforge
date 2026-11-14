# Engine Roadmap — Path to Game 1

High-level roadmap for getting the engine ready to ship **Game 1** (singleplayer, third-person,
stylized low-poly, browser portal release). It is derived from `requirements.md`; it will later
be refined into detailed local roadmaps (stages → steps → atomic tasks, spikes included).
Phase progress is tracked in docs/roadmap/_INDEX.md, not here (P<N> there = Phase N here).

---

## 1. Guiding Principles

1. **Web is the primary target, desktop is the dev target.** Every phase must build and run on
   both Linux (GCC 14 / Clang 19) and WASM (`emcc`). No feature is "done" until it works in the browser.
2. **Async from day one.** VFS, asset loading and scene loading are asynchronous by contract,
   even on desktop where it might be faked synchronously.
3. **Interface-first.** Each module starts with headers + contract comments + tests written by the
   architect (human / Sonnet / Opus); bodies are implemented by cheap models in small sprints.
4. **Headless-testable.** Every subsystem with an external dependency (GPU, window, audio,
   filesystem, network) has a null/fake backend so logic can be verified in CI without a GPU.
5. **Build for Game 1, leave seams for the future.** Don't implement PBR, streaming open worlds,
   multi-threaded SIMD updates, networking or mods now — but avoid designs that block them
   (see §5).
6. **Leaking subsystems first.** Reflection and VFS are consumed by almost everything, so they
   are stabilized early; their interfaces change rarely after Phase 2.

---

## 2. Phase Overview

| Phase | Name                              | Milestone (exit demo)                                              |
|-------|-----------------------------------|--------------------------------------------------------------------|
| 0     | Foundation & Harness              | Empty app builds on GCC/Clang/emcc; tests run in CI                |
| 1     | Core Runtime & Platform           | SDL3 window + input + main loop in browser and desktop             |
| 2     | Reflection, Serialization & VFS   | Reflected struct round-trips JSON/CBOR; async `res://` load in web |
| 3     | Rendering Foundation              | Textured, instanced mesh rendered via Diligent on WebGL2 + Vulkan  |
| 4     | Asset Pipeline (Cooker)           | glTF → cooked binary → loaded through VFS in browser               |
| 5     | Scene & ECS Layer                 | JSON scene with hierarchy loads, simulates, saves                  |
| 6     | Physics (Jolt)                    | Physics playground: bodies, joints, controllable character        |
| 7     | Animation & Audio                 | Animated skinned character walking with sounds                     |
| 8     | Stylized Rendering Features       | Toon shading, water plane, post-processing, auto instancing        |
| 9     | UI Framework (RmlUI + React-like) | Reactive HUD/menu written in the JSX-inspired DSL                  |
| 10    | Editor                            | Edit a scene in-engine: tree, inspector, save/load JSON            |
| 11    | Gameplay Micro-Framework          | Third-person controller + interactions written on the framework    |
| 12    | Web Release Readiness             | Packed, split archives; size/startup budget met; portal SDK hooks  |
| 13    | Game 1 Vertical Slice → Ship      | Game 1 published on a browser portal                               |

Phases are ordered by dependency, not strictly sequential — see §4 for what can run in parallel.

---

## 3. Phases in Detail

### Phase 0 — Foundation & Harness
**Goal:** a reproducible build and an AI-friendly development loop before any engine code.
- Repository layout (`engine/`, `tools/`, `editor/`, `games/`, `third_party/`, `tests/`).
- CMake + presets for: Linux GCC 14, Linux Clang 19, Emscripten (debug/release); C++20 baseline.
- Dependency management for Diligent, Jolt, SDL3, SDL_mixer, EnTT, RmlUI, reflect, cgltf/tinygltf,
  meshoptimizer (pinned versions).
- Unit test framework, sanitizer builds (ASan/UBSan), headless WASM test run (node/browser).
- CI: build matrix + tests + WASM size report per commit.
- `AGENTS.md`, coding conventions, header/contract-comment template, sprint/task template,
  "definition of done" for a task.
- Formatting / static analysis (clang-format, clang-tidy).

**Exit:** `hello` app + sample test pass on all three toolchains in CI.

### Phase 1 — Core Runtime & Platform
**Goal:** engine kernel everything else links against.
- Core utilities: logging, assertions/contracts, error handling (`expected`-style), IDs/handles,
  string hashing, small containers, allocators where needed.
- Math library (vectors, quaternions, matrices, transforms; SIMD-friendly layout).
- Time, frame clock, fixed-timestep driver.
- Task/job abstraction (single-threaded implementation on web for now; API ready for threads).
- Platform layer on SDL3: window, input (keyboard/mouse/touch/gamepad) with action mapping,
  lifecycle (focus/visibility/pause — important for portals), main loop compatible with the
  browser (SDL3 app callbacks / `emscripten_set_main_loop`).
- Null platform backend for tests.

**Exit:** window opens, input events logged, same code in browser and desktop.

### Phase 2 — Reflection, Serialization & VFS *(leaking subsystems)*
**Goal:** stabilize the two cross-cutting systems early.
- **Reflection:** wrapper over `reflect` (compile-time) + EnTT meta (runtime) with a single
  engine-facing API; field attributes/metadata (ranges, hidden, read-only, tooltips) that later
  feed the editor, UI bindings, serialization and (future) network sync. Keep the API isolated so
  C++26 reflection can replace the backend.
- **Serialization:** reflection-driven JSON (dev) and CBOR/MessagePack (release) with identical
  semantics; versioning/migration hooks for saves and scene files.
- **VFS:** mount schemes `res://`, `user://`, `cache://`; async-only read API (futures/callbacks);
  backends: native FS, browser fetch, IndexedDB/persistent storage for `user://`/`cache://`,
  archive (pack) backend, in-memory backend for tests.
- **Asset load logging:** record load order and dependencies from day one (input for Phase 12).

**Exit:** reflected structs round-trip JSON ⇄ CBOR; async load from `res://` works in browser;
save to `user://` persists across page reload.

### Phase 3 — Rendering Foundation
**Goal:** a thin, engine-owned rendering layer on top of Diligent.
- Diligent integration with the dual strategy: **low tier** (WebGL2/GLES) and **high tier**
  (WebGPU/Vulkan/D3D). Game 1 must look correct on the low tier; high tier is a bonus.
- Device/capability detection and tier selection at startup.
- Offline shader pipeline: HLSL → GLSL/WGSL (and SPIR-V for desktop), variants/permutations,
  integrated into the build; shader hot-reload on desktop.
- Resource management: buffers, textures, pipelines, materials (parameter blocks via reflection).
- Camera, frustum culling, simple frame structure (passes: opaque, transparent, post, UI).
- Debug drawing (lines/shapes) — needed by physics and editor.
- Null render backend for headless tests.

**Exit:** textured lit mesh with many instances on WebGL2 (browser) and Vulkan (desktop).

### Phase 4 — Asset Pipeline (Cooker)
**Goal:** offline tool producing engine-native, compact, fast-to-load assets.
- Cooker CLI (desktop-only tool) built from shared engine code.
- glTF/glb import (meshes, materials, skeletons, skins, animations, scene nodes).
- meshoptimizer processing: vertex cache/overdraw optimization, quantization, attribute
  compression, LOD generation, collision mesh generation.
- Engine binary formats for meshes, skeletons, animation clips, textures (web-friendly compressed
  formats where supported, with fallback).
- JSON asset configs → CBOR/MessagePack in release.
- Asset IDs/references, dependency tracking, incremental cooking.
- Runtime loaders (async, via VFS) for each cooked format.

**Exit:** a glTF scene is cooked and rendered in the browser via `res://`.

### Phase 5 — Scene & ECS Layer
**Goal:** the game-world model, used by gameplay, physics, rendering and editor.
- EnTT registry wrapped by engine API + non-ECS-friendly wrappers (entity handles, object-like
  facades for gameplay code).
- Transform hierarchy (parent/child, dirty propagation), names, tags.
- Components registered via reflection (auto-serializable and inspectable).
- Events/signals between systems (EnTT dispatcher), system ordering/update phases.
- Scene format (JSON dev / CBOR release), prefabs/instancing of sub-scenes, async scene loading.
- Render extraction: ECS → render lists (feeds automatic instancing in Phase 8).

**Exit:** a JSON scene with hierarchy and prefabs loads asynchronously, runs, and saves back
identically.

### Phase 6 — Physics (Jolt)
**Goal:** all physics required by Game 1.
- Jolt integration in the fixed-timestep loop; WASM build configuration.
- Rigid bodies, shapes (primitives, convex, cooked collision meshes), layers/filters.
- Joints/constraints; direct velocity/force/torque/impulse API.
- Queries: raycasts, shape casts, overlaps, triggers/contacts → ECS events.
- Character controller suitable for third-person movement.
- Physics components reflected (editable in editor, serialized in scenes); debug draw.
- Interpolation between physics steps for smooth rendering.

**Exit:** playground scene: stacked bodies, jointed objects, a controllable character — in browser.

### Phase 7 — Animation & Audio
**Goal:** characters move and the world sounds alive.
- **Skeletal animation:** clip playback, blending/crossfade, simple state machine,
  GPU skinning (low tier compatible), root motion optional, animation events.
- **Property interpolation:** generic tweening of any reflected property (UI, objects, materials),
  easing curves, timelines.
- **Audio (SDL3 / SDL_mixer):** music, SFX, basic 3D positional attenuation, buses/volume,
  browser autoplay-unlock handling, audio assets via VFS.

**Exit:** animated character with blended walk/run/idle and footstep sounds.

### Phase 8 — Stylized Rendering Features
**Goal:** the Wind Waker-like look within mobile/web budgets.
- Stylized (toon/cel) lighting model, outlines (optional), simple shadows.
- Automatic mesh instancing (batching identical mesh/material pairs from ECS extraction).
- Plane water shader (waves, foam/shoreline, simple reflections/fresnel).
- Basic post-processing chain (tone mapping, color grading, bloom/fog — as budget allows).
- Sky/environment, fog.
- Quality presets per tier; GPU timing/stats overlay.

**Exit:** representative Game 1 test scene at target framerate on a mid-range phone browser.

### Phase 9 — UI Framework (RmlUI + React-like layer)
**Goal:** reactive UI used by both game and editor. *Must be complete before Phase 10.*
- RmlUI integration: rendering through the engine renderer, input routing, fonts, VFS-loaded
  documents/styles.
- Reactive observables (MobX-like) built on reflection: observable state, computed values,
  automatic dependency tracking.
- Virtual DOM layer: components, props/state, diffing, reconciliation to RmlUI elements.
- JSX-inspired C++ DSL for declaring component trees.
- Standard widget set: buttons, text, lists, sliders, input fields, tree view, panels/docking
  primitives (editor needs these).
- Headless UI tests (VDOM diffing tested without rendering).

**Exit:** main menu + HUD + settings screen bound to reflected game state.

### Phase 10 — Editor
**Goal:** in-engine editor sufficient to build Game 1 content.
- Runs as a mode of the engine (desktop first; web build optional).
- Scene tree (hierarchy view, create/delete/reparent, prefabs).
- Reflection-driven property inspector (all component types, custom editors via attributes).
- Viewport: free camera, selection/picking, transform gizmos, debug draw toggles.
- Undo/redo (command-based, reflection-driven property diffs).
- JSON scene save/load; play/stop in editor (snapshot & restore scene).
- Asset browser hooked to the cooker (re-cook on change, hot-reload).

**Exit:** a Game 1 level is built and iterated on entirely within the editor.

### Phase 11 — Gameplay Micro-Framework
**Goal:** a thin, ergonomic layer for writing game logic in C++.
- Gameplay object/behavior model on top of ECS (lifecycle hooks, timers, coroutine-like
  sequences for scripted events).
- Third-person camera (follow, collision, orbit).
- Common gameplay building blocks: triggers/interactables, pickups, dialogue/message hooks,
  checkpoints, save/load of game progress (reflection serialization to `user://`).
- Hot-reload-friendly structure where feasible on desktop.

**Exit:** third-person exploration prototype written entirely on the framework.

### Phase 12 — Web Release Readiness
**Goal:** meet portal constraints (fast start, small download, mobile).
- Release asset packing (CBOR configs, archives) and **asset-log-driven archive splitting**
  (`intro`, `level1`, …) with background downloading and progress reporting.
- WASM size work: LTO, dead-code stripping, feature flags to exclude unused backends/features;
  continuous size budget tracking (target: within the 5–20 MB initial wasm + assets budget).
- Startup time optimization (target 3–10 s to interactive), loading screen.
- Mobile browser specifics: touch controls, orientation/resize, memory limits, context loss.
- Portal integration layer (e.g., CrazyGames SDK: ads hooks, pause/mute, analytics events)
  behind an abstract interface with a null implementation.
- Crash/error reporting and telemetry hooks.

**Exit:** release build of the test level passes size, startup and FPS budgets on target devices
and runs inside a portal test harness.

### Phase 13 — Game 1 Vertical Slice → Ship
**Goal:** prove the engine by shipping.
- Vertical slice: one complete level with final-quality pipeline end to end.
- Fix engine gaps discovered by real content; performance/stability pass.
- Full content production, QA across browsers/devices, portal submission.

**Exit:** Game 1 is live on a browser portal.

---

## 4. Dependencies & Parallelism

```
P0 ─► P1 ─► P2 ─┬─► P3 ─┬─► P4 ─► P5 ─┬─► P6 ─┐
                │       │             ├─► P7 ─┤
                │       └─────────────┴─► P8 ─┤
                └─► P9 (needs P3 for rendering) ─► P10 ─► P11 ─► P12 ─► P13
```
- **Hard dependencies:** Reflection/VFS (P2) before scene, assets, UI, editor. Rendering (P3)
  before RmlUI rendering. UI framework (P9) before Editor (P10). Scene (P5) before physics,
  animation and editor.
- **Parallelizable tracks after P5:** physics (P6), animation/audio (P7), stylized rendering (P8),
  and UI framework (P9, its observable/VDOM core can start right after P2 headlessly).
- **Continuous tracks (all phases):** WASM build health, size budget tracking, tests, and
  early WASM-specific work for Phase 12 (don't leave web constraints to the end).

---

## 5. Future-Proofing Seams (don't build now, don't block)

| Future need                         | Seam to preserve during Game 1                                       |
|-------------------------------------|----------------------------------------------------------------------|
| PBR, multi-camera, portal rendering | Material model and frame structure not hardcoded to one camera/view  |
| Open-world streaming                | Async VFS, archive splitting, scene chunks/sub-scenes as first-class |
| Multi-threaded SIMD entity updates  | Job API, data-oriented components, explicit system read/write sets   |
| Seamless server realms / MMO        | Reflection metadata for net sync; deterministic-friendly fixed step  |
| Mod support                         | VFS mount overlays, data-driven content, stable reflected IDs         |
| C++26 reflection                    | Reflection backend hidden behind engine API                          |

---

## 6. AI-Driven Workflow Alignment

- Each phase starts with an **interface sprint** (architect writes headers, contracts, tests),
  followed by many **implementation sprints** (flash models fill function bodies), followed by
  **human diff review** and integration.
- Tasks are sized to < 1M tokens and minutes of work; every task has automated tests runnable
  headless (null backends) — GPU/browser-dependent checks are separated into manual/visual
  verification steps.
- `AGENTS.md` is updated per phase with module-specific conventions and pitfalls.
- Detailed local roadmaps (per phase → stages → steps), including explicitly marked spikes for
  risky hypotheses, will be derived from this document.

---

## 7. Game 1 Readiness Checklist

- [ ] Builds on GCC 14, Clang 19, emcc; CI green; WASM size tracked
- [ ] Async VFS with `res://`, `user://`, `cache://`; asset load logs
- [ ] Reflection drives serialization, inspector, UI bindings
- [ ] Cooked assets (quantized meshes, LODs, collision) loaded in browser
- [ ] Scene/prefab JSON authoring; CBOR in release
- [ ] Jolt: bodies, joints, forces/velocities, queries, character controller
- [ ] Skeletal animation + property interpolation; audio
- [ ] Stylized shading, water plane, post-processing, automatic instancing on WebGL2
- [ ] Reactive UI (VDOM + observables + DSL) for HUD/menus
- [ ] Editor: scene tree, inspector, gizmos, undo/redo, save/load
- [ ] Gameplay micro-framework + third-person camera/controller
- [ ] Release packing, archive splitting, startup/size/FPS budgets met on mobile
- [ ] Portal SDK integration
