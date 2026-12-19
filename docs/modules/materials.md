# Module: materials

Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Material definitions and instances are authored as JSON and cooked to CBOR: confirmed (render_materials draft).
- Shaders are HLSL text fragments in aspect slots. There is no shader graph: confirmed.
- Modding through raw shaders is not planned, and no space is reserved for it: confirmed.
- Scenes and prefabs reference material instances. A prefab override is stored in the prefab instance record, and the instance receives resolved values: suggested, to confirm.
- Instance-scope parameters use the instance data path of the active backend (renderer). Its limits come from `Capabilities`: on Compatibility, four vec4 values through attributes; on Advanced, the limits of its backend when it exists. Instance-scope textures are allowed only where `Capabilities` allows them (Advanced later; Q2 open): confirmed (2026-12-19, correcting the earlier blanket rejection).
- Default materials ship as text assets in `res://engine/materials/`, stored in the repository next to the engine. Their list is not decided yet: confirmed (S-1).

## Purpose
Material definitions, material instances, their parameter values, the variant identity that finds a compiled ShaderPackage, and the routing of parameters into the material block and into instance data.
It is NOT shader generation or compilation (shader_gen), NOT GPU objects and pipelines (renderer), NOT draw batching (renderer B7), NOT the per-scene instance slot pool (render_extract), NOT the editor UI.

## Public API
- `VariantKey`: value type holding the ordered aspect names, the template id and the template version. Its hash is stable and checked by a golden test.
- `MaterialDef`: name, ordered aspects, template id and the path of its `MaterialSchema`. Authored as JSON, cooked as CBOR, with the ADR-027 version in the file root.
- `MaterialSchema`: written by shader_gen, read here. One entry per parameter: name, type, default, optional min and max, scope (material or instance), texture flag, sRGB flag, hints (unit, step, color). Types are the types reflected from the shader. Separate from the argument struct of a `ui_shader` (shader_gen).
- `MaterialInstance`: a reference to a `MaterialDef` and sparse parameter overrides. Handle: `MaterialInstanceHandle`, tag declared in this module.
- `load_material(path)`: asynchronous through vfs. The result arrives on the loop thread.
- `find_variant(VariantKey)`: returns a `ShaderPackageHandle` from the variant table written by the cooker. Empty when the variant is not in the build.
- `set_param` and `get_param`: by name. Types and ranges are checked here.
- `build_params(instance)`: returns the material block bytes and the instance data bytes (renderer `InstanceData`) for one draw item of a `FrameSnapshot`.
- `MaterialError` (enum class): `NotLoaded`, `VariantMissing`, `SchemaVersion`, `UnknownParam`, `InstanceLayoutTooLarge`, `InstanceTextureUnsupported`.

## Consumer summary
For agents of modules that create material instances or build draw items: render_extract, rml_ui, gizmo, editor_viewport.
- Load a material instance with `load_material`; it draws nothing until its definition, schema and variant are loaded (B4).
- Set parameters with `set_param` by name. An unknown name returns empty; a wrong type is a violation and changes nothing (B5).
- Parameter values are clamped to their range, with a logged check (B6).
- `build_params` gives the data for one draw item; the renderer chooses how instance data reaches the GPU and merges items that share a pipeline, mesh and argument block (renderer B7, B27).
- A material whose instance data does not fit the active backend is not loaded (B8). A material with instance textures is not loaded where the backend has none (B9).
- Colour parameters are given in sRGB and used linear (B10).
- Default materials load with the same calls as game materials; a game material with the same name overrides the default (B14).
- Threading: loop thread only.

## Threading model
Loop thread for every call. Cooked files are read through vfs; their results are delivered on the loop thread. Agrees with constraints.md.

## Behavior rules
- B1: A definition or schema whose version differs from the build fails to load with `SchemaVersion` (ADR-027). The editor migrates; the game does not.
- B2: `VariantKey` is made from the aspect names, the template id and the template version. Parameter values never change it.
- B3: `find_variant` returns empty when the variant is not in the build's variant table. This is not a violation.
- B4: A material instance draws nothing until its definition, its schema and its variant package are loaded (default).
- B5: `set_param` with a name missing from the schema returns empty and changes nothing (default). With a name present but a different type, it is a caller violation: check logs it and the value stays unchanged.
- B6: A value outside [min, max] is clamped to the range and logged with check (default).
- B7: Material-scope parameters go into the material's uniform block. Instance-scope parameters go into instance data. A change marks the affected block or instance dirty for the next snapshot (default).
- B8: Instance-scope parameters of one material must fit `Capabilities.instance_data_bytes` of the active backend. On Compatibility that is four vec4 values. A schema that does not fit is `InstanceLayoutTooLarge` at load and is never drawn (default; the check is repeated for each backend the build contains).
- B9: A texture parameter holds a res:// path. Material-scope textures are always allowed. An instance-scope texture is `InstanceTextureUnsupported` at load when `Capabilities.instance_texture_slots` is zero, and it is allowed otherwise (default).
- B10: Colour parameters are authored in sRGB and stored and used as linear values (ADR-030, default).
- B11: `get_param` of a value never set returns the schema default (default).
- B12: The runtime never reads aspect files or templates. A change to them needs a cook (default).
- B13: Changes made at run time stay in CPU memory. Cooked instance records are read-only at run time (default).
- B14: Default materials and their schemas are read from `res://engine/materials/` by the same calls as game materials. A game material with the same name overrides the default (default).

## Design rules
- Parameter types: float, int32_t, uint32_t, bool, float2, float3, float4 (math types) and a texture path. int32_t and uint32_t are used as reflected, with no conversion (default).
- Material-scope parameters are packed into one PerMaterial uniform block per material, std140 layout, 16-byte aligned (renderer rule). Material textures are PerMaterial bindings.
- Instance-scope parameters are packed in the layout the package declares for the instance block. The bytes go to renderer `InstanceData`; this module does not choose attribute slots or buffers (renderer B27).
- Names are compared as strings only in `load_material`, `set_param` and `get_param`. No per-frame structure holds a string.
- The variant table is a CBOR file written by the cooker: keys are `VariantKey` hashes, values are package paths.
- CBOR keys use 32-bit stable ids (ADR-028).

## User messages
None.

## Test strategy
Tests use doctest (ADR-010), in tests/materials_test.cpp. Fakes: the renderer's Null backend with a fixture shader package and a capability profile per backend; an in-memory vfs fake that serves CBOR fixtures; a fixture `MaterialSchema`.
- `VariantKey` hash golden values; two instances with different values give the same key (B2).
- A missing variant returns empty (B3).
- A version mismatch fails to load (B1).
- An unknown name returns empty; a wrong type leaves the value unchanged (B5).
- Clamp and one check log per clamped value (B6).
- Scope routing: material parameters in the block, instance parameters in instance data, dirty flags (B7).
- An instance is not drawn until everything is loaded (B4).
- A colour parameter converts from sRGB to linear (B10).
- A default material is overridden by a game material with the same name (B14).
- An instance layout that fits Compatibility but not a smaller profile fails with `InstanceLayoutTooLarge` (B8).
- An instance texture loads under a profile with slots and fails with `InstanceTextureUnsupported` under one without (B9).
Not in doctest: the colour result on screen (renderer B23 comparison tool). The generated shader code for each target is tested in shader_gen.

## Decisions
- Module decisions only: no ADR is written for this module.
- Global ADRs followed: ADR-012, ADR-015 (variants are compiled offline), ADR-027, ADR-028, ADR-030.
- Owner of the per-scene instance slot pool: render_extract (decided 2026-12-19, M-1).
- Instance limits and texture rules follow renderer `Capabilities` (2026-12-19).
