# Modules

Hard limit: 1 line per module. Module list: one line each, no prose.
Details of a module live in docs/modules/<name>.md; this file only lists them.

Row format: docs/templates.md (module list row).
- depends on: the only place of dependencies; module docs do not repeat them. Module names and lib names (docs/libs/<name>.md, the doc may not exist yet) separated by commas, or "none". Scripts read this column; "used by" is computed
- keep the list sorted by dependency level: modules with no dependencies first.
  Exception: common and clock form a cycle (common's resource_id.cpp uses clock; clock uses common). Both are listed as one level.
- a module is added here in the same Delta as its first docs/modules/<name>.md,
  or earlier, when the architecture chat names it
- a module is renamed or removed only with a note in the Delta
- implementation status of modules: not stored in a file. The list of docs/modules/*.md files is the list of designed modules.

| name | purpose | depends on |
|---|---|---|
| diagnostics | stack trace as text: `stacktrace()` (boost, emscripten, noop backends) | boost-stacktrace (system) |
| common | runtime handles, container and fixed-width integer aliases, expected alias, failEmptyCall, ResourceId (52 bits, ADR-036), fixed_string; hashed_string with 32-bit ids (ADR-028) | boost-container, boost-unordered, boost-circular_buffer, entt, tl-expected, diagnostics, clock (resource_id.cpp only) |
| clock | duration, monotonic_now() and time_now(), pause mask and clocks | common, logging |
| jsbridge | JS text (EM_ASM, EM_JS) in one place; one function, reads a page element's text (web only, the shell's manifest element) | none |
| logging | loggers, sinks, contract check `check` (ADR-009), check levels and groups (ADR-022) | common, spdlog, diagnostics |
| workers | thread pool for tools and non-portal games: parallel_for by index, size max(1, hardware_concurrency / 2) with an override (ADR-040); no thread in portal builds | common, logging |
| math | value types and functions with the Godot 4.8 API: vectors, quaternions, bases, transforms, projections, boxes, planes, rectangles, linear colors (ADR-021) | common, logging, bvh |
| eventloop | main loop, frame and fixed schedules, timers, turn hooks, coroutines, io thread of the desktop | common, clock, logging |
| reflection | field descriptions: annotated fields, open attribute set, runtime access through entt::meta (ADR-024), stable ids (ADR-016, ADR-028) | common, reflect (lib), entt (lib) |
| observables | headless reactive UI state: observable, computed, reaction, collection patches, flush per graph (ADR-031) | common, logging, reflection, eventloop |
| vfs | async virtual file system (res://, user://, cache://, remote://; ADR-025, ADR-026); public Backend interface | common, logging, eventloop, jsbridge |
| serialization | JSON (yyjson) and CBOR (TinyCBOR) of reflected values, same semantics; no file root of its own for Resource files (resource module, ADR-037) | common, reflection, logging, yyjson (lib), TinyCBOR (lib) |
| resource | any registered Resource class saved and loaded through its file (ADR-037); ResourceId in the file root (ADR-036); ResourceRef<T> (ADR-039); ResourceSlots interface, implemented by resource_loader; nested resources; tags, versions per type | common, logging, eventloop, reflection, serialization, vfs |
| config | typed project and user settings: layers, quality presets, boot snapshot, live changes at frame start; calibration is not here | common, reflection, serialization, vfs, logging |
| bundles | release transport of cooked and Resource payloads: one ZIP on desktop, downloaded chunk ZIPs in cache:// on web; Manifest (a Resource: paths and plans); bytes by ResourceId; download queue; zstd entries | common, logging, eventloop, vfs, resource, jsbridge, minizip-ng (lib), zstd (lib) |
| resource_loader | owner of loaded resources: slots behind ResourceRef (ADR-039); load by ResourceId or by path, in dev and release; dev index and `.meta`; dev hot reload; decode and upload time slices; loader registry per cooked type | common, clock, logging, eventloop, vfs, resource, bundles, config |
| ecs | entity world: World over entt registry, hierarchy, names, scene membership, deferred structure changes, structural events (ADR-029) | common, logging, reflection, eventloop, entt (lib) |
| scene | transform state for interpolation between fixed steps, teleport, part setters, world transforms; Node wrapper over World entities | math, eventloop, clock, common, ecs |
| render_extract | per-frame extraction from ecs: core render components, light conversion (ADR-034), CPU culling, shadow views, frame light block, pool of instance slots; loop thread | common, math, logging, ecs, scene, materials, renderer, config |
| scene_loader | scene resource (.scn); instantiation into an ecs World, detached; instances with overrides by NodePath; packing back; path repair | common, logging, math, reflection, serialization, resource, ecs, scene |
| memory | frame arena and per-type pools, lazy init (late, before the first game) | to be set |
| tasks | task/job abstraction, single-threaded first (later) | to be set |
| platform | window, lifecycle, platform event queue (open kinds); graphics context is the renderer's | common, eventloop, SDL3 (desktop), emscripten C API (web) |
| input | keyboard, mouse, gamepads, touch from SDL3 (ADR-013); action system; pause filter; UI capture for gui; contract not complete | clock, platform, eventloop, common, reflection, serialization, vfs, logging, SDL3 |
| browser_games_portal | adapter over one browser games portal SDK, ads and portal pause; compiled only into portal builds | platform, jsbridge, eventloop |
| resource_formats | cooked binary formats of meshes, skeletons, clips, textures (per target, ADR-035) and hulls; SpanReader; zero-copy layout; no pointers in files; reader and writer are this module | common, math, logging |
| renderer | device, surfaces, views, GPU resources, placeholder texture, ShaderPackage type and file format, argument and frame light blocks, frame submission for shadow and main views, debug geometry pass (B51), post-processing (bloom, exposure, tone curve), 3D and UI MSAA, UI pass for gui, frame stats and GPU time (ADR-030) | common, math, logging, config, clock, platform, eventloop, vfs, serialization, resource_formats, diligent (lib) |
| gizmo | immediate debug and editor shapes built as CPU data (DebugList for renderer), frame and fixed-step lifetimes, tags for picking, release no-op (group GIZMO, ADR-022) | common, math, clock, eventloop, config, renderer |
| texture_transcode | web texture transcoding of KTX2 in one Web Worker (SIMD-only basisu transcoder); block cache writes; format chain per device (ADR-042) | common, logging, vfs, jsbridge, bundles, resource_formats, renderer, basisu (lib) |
| materials | definitions, instances and schemas as Resource classes (ADR-037); typed parameters (ParamRef), variant identity with quality tier, texture values as ResourceRef; runtime only, no shader compilation | common, math, logging, resource, resource_loader, vfs, renderer |
| shader_gen | offline, cooker and editor only: aspect HLSL generation, depth-only variants, ui_shader code with generated argument block, frame light block, external DXC and SPIRV-Cross, GLSL translation, reflection; saves ShaderPackage and MaterialSchema through their owners | common, logging, resource, vfs, reflection, renderer, materials, jinja2cpp (lib), dxc (binary), spirv_cross (lib) |
| cooker | offline cook as a static library inside archforge-headless: PNG, glTF and GLB import, basisu encoders, chunk plans and cook report, game type registration; no graphics library (ADR-041) | common, logging, reflection, serialization, resource, resource_formats, scene_loader, bundles, vfs, workers, shader_gen, materials, texture_transcode, basisu (lib), tinygltfv3 (lib), MikkTSpace (lib), meshoptimizer (lib), spirv_cross (lib), dxc (binary) |
| gui | headless-first UI: RmlUi 6.3 adapter over renderer and input, keyed DOM diff, property bindings, VirtualList, element shaders, UI packs with their textures; partial contract | common, math, clock, logging, eventloop, platform, input, vfs, renderer, materials, resource_loader, observables, reflection, serialization, ecs, jsbridge, rmlui (lib) |
