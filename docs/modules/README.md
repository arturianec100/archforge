# Modules

Hard limit: 1 line per module. Module list: one line each, no prose.
Details of a module live in docs/modules/<name>.md; this file only lists them.

Row format: docs/templates.md (module list row).
- depends on: the only place of dependencies; module docs do not repeat them. Module names and lib names (docs/libs/<name>.md, the doc may not exist yet) separated by commas, or "none". Scripts read this column; "used by" is computed
- keep the list sorted by dependency level: modules with no dependencies first.
  Exception: common and clock form a cycle (common's asset_id.cpp uses clock; clock uses common). Both are listed as one level.
- a module is added here in the same Delta as its first docs/modules/<name>.md,
  or earlier, when the architecture chat names it
- a module is renamed or removed only with a note in the Delta
- implementation status of modules: not stored in a file. The list of docs/modules/*.md files is the list of designed modules.

| name | purpose | depends on |
|---|---|---|
| diagnostics | stack trace as text: `stacktrace()` (boost, emscripten, noop backends) | boost-stacktrace (system) |
| common | runtime handles, container and fixed-width integer aliases, expected alias, failEmptyCall, AssetId (52 bits), fixed_string; hashed_string with 32-bit ids (ADR-028) | boost-container, boost-unordered, boost-circular_buffer, entt, tl-expected, diagnostics, clock (asset_id.cpp only) |
| clock | duration, monotonic_now() and time_now(), pause mask and clocks | common, logging |
| jsbridge | JS text (EM_ASM, EM_JS) in one place; empty for now | none |
| logging | loggers, sinks, contract check `check` (ADR-009), check levels and groups (ADR-022) | common, spdlog, diagnostics |
| math | value types and functions with the Godot 4.8 API: vectors, quaternions, bases, transforms, projections, boxes, planes, linear colors (ADR-021) | common, logging, bvh |
| eventloop | main loop, frame and fixed schedules, timers, turn hooks, coroutines, io thread of the desktop | common, clock, logging |
| reflection | field descriptions: annotated fields, open attribute set, runtime access through entt::meta (ADR-024), stable ids (ADR-016, ADR-028) | common, reflect (lib), entt (lib) |
| observables | headless reactive UI state: observable, computed, reaction, collection patches, flush (ADR-031) | common, logging, reflection, eventloop |
| vfs | async virtual file system (res://, user://, cache://; ADR-025, ADR-026) | common, logging, eventloop, jsbridge |
| serialization | JSON (yyjson) and CBOR (TinyCBOR) of reflected data; versioned file roots (ADR-027, ADR-028); no migration code | common, reflection, logging, yyjson (lib), TinyCBOR (lib) |
| config | typed project and user settings: layers, boot snapshot, live changes at frame start; calibration is not here | common, reflection, serialization, vfs, logging |
| ecs | entity world: World over entt registry, hierarchy, names, scene membership, deferred structure changes, structural events (ADR-029) | common, logging, reflection, eventloop, entt (lib) |
| scene | transform state for interpolation between fixed steps, teleport, part setters, world transforms; Node wrapper over World entities | math, eventloop, clock, common, ecs |
| scene_loader | scene reference type checks (skip with warning, keep id on save); contract not written yet | common, logging, vfs |
| memory | frame arena and per-type pools, lazy init (late, before the first game) | to be set |
| tasks | task/job abstraction, single-threaded first (later) | to be set |
| platform | window, lifecycle, platform event queue (open kinds); graphics context is the renderer's | common, eventloop, SDL3 (desktop), emscripten C API (web) |
| input | keyboard, mouse, gamepads, touch from SDL3 (ADR-013); action system; pause filter; UI capture for gui; contract not complete | clock, platform, eventloop, common, reflection, serialization, vfs, logging, SDL3 |
| browser_games_portal | adapter over one browser games portal SDK, ads and portal pause; compiled only into portal builds | platform, jsbridge, eventloop |
| renderer | device, surfaces, views, GPU resources, shader package loading, argument blocks, frame submission, UI pass for gui, colour composition, frame stats (ADR-030) | common, math, logging, config, clock, platform, eventloop, vfs, diligent (lib) |
| materials | material definitions, instances, parameter values and routing, variant identity (VariantKey), default materials from res://engine/; runtime only, no shader compilation | common, math, logging, serialization, vfs, renderer |
| shader_gen | offline: aspect HLSL generation, ui_shader templates with generated argument blocks, DXC and SPIRV-Cross, reflection; writes ShaderPackage and MaterialSchema; cooker and editor only | common, logging, serialization, vfs, reflection, renderer, materials, DXC (lib), SPIRV-Cross (lib), jinja2cpp (lib, Q-017) |
| gui | headless-first UI: RmlUI 6.3 adapter over renderer and input, keyed DOM diff, property bindings, VirtualList, element shaders, UI packs (ADR-031; ADR-032 not used); partial contract | common, math, clock, logging, eventloop, platform, input, vfs, renderer, observables, reflection, config, serialization, jsbridge, rmlui (lib) |
