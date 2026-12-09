# Draft: render_materials (materials, aspects, batches)

Pre-contract draft. Not decisions. Part of the renderer contract (docs/modules/renderer.md) when written;
the materials part may split into its own module.
Sources: the materials and aspects report (2026-12-09) and the architecture chat that led to it.
Tags: [human] = stated by the human; [chat] = proposed by the chat, not yet confirmed.

## Identity (Purpose candidates)
- [chat] Material and aspect model for the renderer on Diligent: aspects, template, variant registry,
  material instances, instanced batches per scene.
- [chat] NOT: Diligent internals (libs/diligent.md), offline shader compilation (cooker),
  scene file format (scene_loader), extraction of draw data from ecs (render_extract).

## Context
- [human] Targets: web (WebGL2 through Diligent; Firefox must work; no browser extensions) and desktop Linux.
- [human] Web budget: Good = 10 MB download, 5 s to main menu on Nokia 5.4 (Adreno 610). See constraints.md.
- [chat, ADR-014] Diligent is the renderer library on web and desktop. Debug spike: +49 KB brotli
  for Diligent against an SDL-only build. Release size and real assets not measured.
- [chat, ADR-015] Shaders are HLSL. DXC compiles every target. For web, SPIRV-Cross turns SPIR-V
  into GLSL ES 300 offline. The browser never compiles shaders and ships no DXC or SPIR-V tools.
- [human] Text fragments only. No shader graph.
- [human] Material instances as JSON (authoring) and CBOR (cooked). Modding is far away; the
  material format may be redesigned then, so no reserved space now.
- [human] Modding through raw shaders is not planned now.

## Aspects (on disk)
- [chat] Folder rendering/aspects/ (path set in project settings). Aspect name = folder name.
- [chat] Files <slot>.hlsl, one per slot. An empty file means the slot is not filled.
- [chat] Slot list and files are read through VFS, like other resources. A file with an unknown
  slot name is a generation error.
- [chat] defaults.json at the aspect root describes its parameters (see Material parameters).
- [chat] No manifest. An aspect knows no other aspect. The generator has no dependency logic.
- [chat] Symbol names, prefixes and collisions belong to the aspect. Generator and editor do not check them.
- [chat] Aspects may declare macros. DXC expands them before compiling. All macros share one namespace;
  collisions are the aspects' problem.
- [chat] Aspects never know location or binding (see Resource binding).

## Template and slots
- [chat] Template: a separate file with glue, slot names and fill logic (Jinja-style for loops).
  One template at the start; more later.
- [chat] main() and structs passed between stages are written in the template directly, with no slot.
- [chat] Common slots: common_macros_decl, common_types_decl, common_fns_decl, common_uniforms.
- [chat] Vertex slots: vs_macros_decl, vs_types_decl, vs_fns_decl, vs_in_fields, vs_out_fields,
  vs_uniforms, vs_main_body.
- [chat] Fragment slots: ps_macros_decl, ps_types_decl, ps_fns_decl, ps_in_fields, ps_out_fields,
  ps_uniforms, ps_main_body.
- [chat] Slot order is fixed by the template. Fragments inside one slot follow the aspect order of the material.
- [chat] Low-level slots only. Lighting is an aspect that writes ps_main_body. No high-level slots.
- [chat] Later, with the first compute or geometry stage (about game 10): instance_access and those stages.

## Variant key
- [chat] Ordered aspect list + template name and version + DXC version + compile flags.
- [chat] Material parameter values are not in the key.
- [chat] The cooker builds only variants that material instances in the build reference (closure).

## Resource binding
- [chat] The template declares interfaces and resources. Aspects do not declare location or binding.
- [chat] Open check: does DXC assign location and binding automatically when no attributes are given
  (our version)? If yes, the template need not emit them.

## Material parameters
- [chat] Names and types come from compiler reflection. No HLSL parsing.
- [chat] defaults.json per parameter: default, min, max (min and max optional).
- [chat] Editor hints, optional, in the same entry: unit (string), step (number), color (bool).
  Adding hints does not break existing files.
- [chat] Parameter in code, not in defaults.json: warning, value 0.
- [chat] Entry in defaults.json, not in code: error.
- [chat] Value type not matching reflection: error.
- [chat] Unknown key inside a parameter entry: error (catches typos in hints).
- [chat] Ranges and hints are not part of the shader: changing them needs no recompile.
- [chat] Inspector shows parameters after the variant's first compile. Reflection is cached by variant hash.
- [chat] int and uint from reflection are used as they are (no conversion).

## Batches and instancing
- [chat] Batch = instances of one mesh with one variant, inside one scene. One draw call per batch.
- [chat] "Batch" means only instanced meshes. A single mesh is drawn alone.
- [chat] Batches live inside their scene. They are not shared between scenes.
- [chat] Batches are built at scene load, not at cook time.
- [chat] Unloading a scene frees its batches. Slots are freed through a free list; other instance
  indices do not shift.
- [chat] Instance index: vertex attribute with divisor 1, one index buffer per batch. The UBO limit
  (1024 elements) does not apply. Grass uses the same path.
- [chat] Visible slots are refreshed each frame and uploaded in one buffer update. Cost grows with
  the number of visible instances.
- [chat] GLES per-instance data: small values through instanced attributes in one buffer keyed by slot.
  When parameters grow or change often, move to a texture or a UBO with dirty flags.
- [chat] A batch of one mesh: instanced attributes are enough.
- [chat] Data shared by the whole batch: uniforms.
- [chat] Per-frame parameters may be declared by an aspect in a UBO. The generator follows std140.
- [chat] Not used: WEBGL_multi_draw. Diligent does not expose it, and bypassing Diligent is not accepted.
- [chat] Later (about game 10): indirect draw and compute. The renderer API is prepared now: draw
  requests instead of direct draw calls, per-instance access through a template macro, a variant key
  without draw details.

## Scenes and prefabs
- [chat] Scene source is JSON, edited by the editor. The cooker converts it to CBOR.
- [chat] A scene stores instances: mesh reference, material instance reference, transform, parameters.
- [chat] Prefab overrides are stored in the prefab instance record and resolved at load. The batch
  receives resolved values.
- [chat] Runtime changes stay in CPU memory and are not written to the scene file.
- [chat] No state saves tied to batches. The game save format is not described.

## Editor and generation
- [chat] A button generates an HLSL file from the chosen aspects, for the linter. The file lies in a
  project subfolder, is git-ignored, and is overwritten each time. The editor writes it and never reads it.
- [chat] Edits are made in aspect files, never in the generated file.
- [chat] The generated linter file has markers // BEGIN aspect:<name> and // END aspect:<name>. Only the
  editor uses them, to map linter errors to aspects.
- [chat] Game build shaders have no markers. Compiler errors at build time are shown as they are, not
  mapped to an aspect.
- [chat] Generation errors and linter errors go to the editor log with the aspect name.

## Errors
- [chat] Contract violations: check (ADR-009). Generation errors: log with the aspect name.

## Test strategy (draft)
- [chat] Needs a null device and an in-memory VFS (constraints.md). Generator tests use fixture aspects.
  Final shape decided with the contract.

## Open checks (do not block start)
1. Diligent: does it support a vertex buffer offset? Needed to pack batch indices into one buffer.
   If not, one buffer per batch.
2. DXC: automatic location and binding without attributes, in our version.
3. SPIRV-Cross: are varying and uniform names kept in the GLSL ES 300 output? Needed for debugging.
4. Template engine: see Q-017. Check whether jinja2cpp reports template and aspect line numbers.
   Version 1.3.2 is said to support C++20; last commit date not checked.
5. Draw call cost on Nokia 5.4 and on desktop. Needed to estimate batches per frame.
6. Number of materials and variants in a web build. Sets how strict the closure limit must be.

## Considered and not chosen
- Shader graph: not needed (human).
- Runtime shader compilation in the browser: no compiler there; compile cost on Adreno 610 causes stalls.
- GLSL 4.50 as source: a second source language; D3D would still need a translation (ADR-015).
- HLSL2GLSLConverterLib: no macro expansion, strict GLES typing, old readme (ADR-015).
- Ogre3D .material: techniques and passes, shader programs referenced by name. Data refers to
  programs; shaders stay separate.
- Filament .mat: one material(inout MaterialInputs) function written by the author; the engine
  generates the rest from a template; matc compiles variants offline. Closest to the aspect model.
- Godot materials: easier to read than Filament for the human; no direct model taken.
- Modding through raw shaders: postponed; JSON and CBOR material instances instead.

## Defaults taken (chat)
- int and uint from reflection are used as they are.
- An empty slot file is valid and means "not filled".
- An unknown file name in an aspect folder is a generation error.
- Variants are compiled offline by the cooker. The browser compiles nothing.
- Aspect folder default: rendering/aspects/.
- The generated linter file is in a project subfolder and git-ignored.
- Build compiler errors are shown without an aspect mapping.
