# Module: shader_gen

Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.
Length: above the 150-line module limit. The limit for this module must be raised to 220 lines in docs/README.md (pending, not in this delta).

## Requirements (from the human)
- One module for material aspect generation and for `ui_shader`: confirmed (2026-12-19).
- `ui_shader` is an engine resource. It holds its language, template text, source files, build settings and the name of its argument struct. Its input is that resource, not a loose HLSL file: confirmed (2026-12-19).
- The shader is a template. Its uniform block is generated from the argument struct; the shader text does not declare the block by hand: confirmed (2026-12-19).
- The argument struct is written in game code and registered in runtime reflection. Its fields are edited in the inspector through an argument asset holding values, except fields with a source: confirmed as direction (S-2).
- Texture fields: the argument asset stores a texture asset path, and code may set a texture handle directly: confirmed as direction (S-2).
- Every shader is generated for each target the build needs (Compatibility, Advanced). Instance data access is generated per target and is not written by hand in templates: confirmed (2026-12-19).
- All shaders are HLSL compiled by DXC. The browser compiles nothing (ADR-015): accepted.
- Aspects are text folders. Engine defaults are in `res://engine/aspects/`; game aspects are in game assets: confirmed (S-1).
- Only the cooker and the editor link this module. Games do not (default).
- The editor writes a linter file that is never read back (default).

## Purpose
Offline shader work: generating HLSL for material variants from aspects and a template, for each target; compiling `ui_shader` templates into shaders with a generated argument block; compiling HLSL with DXC; translating SPIR-V to GLSL ES 300 for web; extracting reflection; writing the ShaderPackage (renderer) and the MaterialSchema (materials).
It is NOT runtime loading (renderer), NOT material definitions (materials), NOT GPU objects (renderer), NOT argument asset values (their owner is not decided), NOT the editor UI, NOT file scanning (the cooker calls this module).

## Public API
- `AspectFolder`: reads one aspect folder. File names are the slot names (Design rules).
- `Template`: id, version and text. Its engine sits behind the `TemplateEngine` interface; the engine is open (Q-017).
- `generate_variant(VariantKey, aspect folders, BackendKind)`: returns `GeneratedSource` for one target: the combined HLSL, a slot map and the linter text.
- `compile_variant(GeneratedSource, CompileSettings)`: returns a `VariantPackage`: a ShaderPackage record and a MaterialSchema.
- `ArgStruct`: the description of an argument struct, read from the game's reflection registration: name and fields. Each field has a name, a type and annotations (range, category, source). Types: float, int32_t, bool, float2, float3, float4, colour (sRGB), enum (stored as int32_t), texture. Nested structs and arrays are not types.
- `UiShaderResource`: language (HLSL), template text with the slot `args_block`, source files, entry points, the name of its ArgStruct, build settings.
- `generate_args_block(ArgStruct)`: returns the HLSL text of the block (a cbuffer named `ui_args`), the std140 layout and its 32-bit layout hash. Texture fields are declared outside the block.
- `compile_ui_shader(UiShaderResource, ArgStruct, CompileSettings)`: returns a ShaderPackage with the block layout and the `animated` flag, one per target.
- `CompileSettings`: DXC version, flags, the target (`BackendKind`: Compatibility or Advanced) and the argument block size limit (from config `render.arg_block_max_bytes`).
- `ShaderCompiler`: interface over DXC and the translator. Tests install a fake.
- `GenError` (enum class): `UnknownSlotFile`, `SchemaMismatch`, `CompileFailed`, `TemplateInvalid`, `TooManyInstanceSlots`, `ArgsTooLarge`, `ArgsFieldUnsupported`, `ArgsNameReserved`.

## Consumer summary
For the cooker and the editor, which run this module offline.
- `generate_variant` and `compile_variant` produce the package and the schema for one material variant and one target (B1, B13).
- `compile_ui_shader` needs the ArgStruct of the game. The cooker and the editor get it by running the game's reflection registration (B16, B19).
- The argument block is generated, never written by hand. Its layout hash is stored in the package (B17, B22).
- Instance data access is generated for each target; templates never name attributes or buffers (B26).
- Errors come back as `GenError` values; the log names the aspect, the template, the target or the field (B2, B8, B10, B12).
- A variant id is stable for the same inputs and tool versions, and differs per target (B13).
- Runtime code never links this module; it loads packages through renderer and schemas through materials.
- Threading: a single thread per run.

## Threading model
Offline tool, one thread per run. Not used in the game build and never called from the loop thread of a game.

## Behavior rules
- B1: `generate_variant` reads only the aspect folders it is given and the template. It reads no other aspect.
- B2: An aspect file whose name is not a slot name is `UnknownSlotFile`; the log names the aspect.
- B3: An empty slot file is valid and means the slot is not filled (default).
- B4: Slot order is set by the template. Fragments in one slot follow the aspect order of the material (default).
- B5: The linter text marks each aspect's code with BEGIN and END lines. The game shader output has no markers (default).
- B6: Compiler errors in game builds are shown as the compiler produced them; they are not mapped to aspects (default).
- B7: A parameter declared by the shader and missing from defaults.json is a warning, and its value is 0 (default).
- B8: A defaults.json entry with no shader declaration is `SchemaMismatch`.
- B9: A defaults.json type that differs from the reflected type is `SchemaMismatch`.
- B10: An unknown key in a defaults entry is `SchemaMismatch`, so typos in hints are caught (default).
- B11: Hints and ranges do not change the variant id; changing them needs no recompile (default).
- B12: Instance-scope material parameters that do not fit `Capabilities.instance_data_bytes` of the target are `TooManyInstanceSlots`. The check runs once per target the build contains (materials B8).
- B13: The variant id is a hash of the `VariantKey`, the template version, the DXC version, the flags and the target. The same inputs give the same id (default).
- B14: The template version is part of `VariantKey`. Changing the template bumps it (default).
- B15: The editor writes the linter file and never reads it back (default).
- B16: `ui_shader` takes its sources, its template and its ArgStruct only. It reads no aspect and no material template (default).
- B17: The argument block is generated from the ArgStruct fields, in declaration order, with std140 layout. A template that declares a block named `ui_args` is `ArgsNameReserved` (default).
- B18: Fields with a source attribute are filled by the engine and are never stored in argument assets. Accepted sources: `Clock` (float seconds from clock) and `ElementSize` (float2 pixels from rml_ui). Any other source is `ArgsFieldUnsupported` (default).
- B19: Fields that are nested structs, arrays, or of a type not listed in Public API are `ArgsFieldUnsupported` (default).
- B20: A block larger than the limit in `CompileSettings` is `ArgsTooLarge`. The limit is 256 bytes by default (config `render.arg_block_max_bytes`) (default).
- B21: Texture fields do not enter the block. Each one becomes a texture and a sampler declared outside it, bound per draw (renderer Q2 seam). More than four texture fields are `ArgsFieldUnsupported` (default).
- B22: The package stores the block layout and its 32-bit layout hash. The runtime compares the hash with the registered ArgStruct (renderer B24).
- B23: A `ui_shader` whose ArgStruct has a `Clock` field produces an animated package; its elements are redrawn every frame (default).
- B24: A field name that is an HLSL reserved word or starts with `arf_` is `ArgsNameReserved` (default).
- B25: Outputs are written through vfs as whole files (ADR-026).
- B26: The generator provides one macro per target that reads the i-th vec4 of the instance data of the current draw item (`arf_instance_vec4(i)`). On Compatibility it reads the instance attributes; on Advanced it reads the instance storage buffer at the instance index. A template that names an attribute or a buffer directly is `TemplateInvalid` (default).

## Design rules
- Slot file names, fixed and used by the template in this order:
  - common: `common_macros_decl`, `common_types_decl`, `common_fns_decl`, `common_uniforms`
  - vertex: `vs_macros_decl`, `vs_types_decl`, `vs_fns_decl`, `vs_in_fields`, `vs_out_fields`, `vs_uniforms`, `vs_main_body`
  - fragment: `ps_macros_decl`, `ps_types_decl`, `ps_fns_decl`, `ps_in_fields`, `ps_out_fields`, `ps_uniforms`, `ps_main_body`
- `main()` and the structs between stages are written by the template, not by an aspect.
- Only low-level slots exist. Lighting is an aspect that writes `ps_main_body`.
- The instance macro of B26 is declared in `common_macros_decl` for each target. For Compatibility the vertex stage declares the attribute inputs for slots 8 to 11; for Advanced it declares the storage buffer. Both are generated, never written by an aspect.
- A `ui_shader` template is a shader template: its body uses the ArgStruct fields by name. The generator writes the block into the slot `args_block`.
- `ui_shader` vertex inputs are standard, not struct fields: `uv` (float2, TEXCOORD0) and colour (float4, premultiplied, gamma space, COLOR0) (default).
- The argument block is a cbuffer named `ui_args`, with an explicit register for the PerInstance frequency (renderer B26).
- Texture fields become `tex_<field>` and `samp_<field>`, bound per draw.
- Source fields: `Clock` is a float; `ElementSize` is a float2. The engine fills both. The inspector shows them read-only.
- Macro and symbol names belong to the aspects. The generator does not check collisions (default).
- The template binds every resource explicitly by frequency (PerFrame, PerPass, PerMaterial, PerInstance). It does not rely on automatic binding (default; verify in DXC).
- Macros are expanded by DXC before compiling.
- Aspect folders: `res://engine/aspects/` for engine defaults, and the game's aspect folder (default `rendering/aspects/`, set in project settings).
- The linter file goes to a git-ignored subfolder of the project and is overwritten each run.
- Output payloads: GLSL ES 300 for Compatibility, SPIR-V for Advanced when it exists. WGSL is added later with an ADR-015 update.

## User messages
None.

## Test strategy
Tests use doctest (ADR-010), in tests/shader_gen_test.cpp. The fake `FakeShaderCompiler` returns canned reflection and bytes. Fixture aspects, templates and an ArgStruct fixture are in tests/fixtures/shader_gen/.
- Each file maps to its slot; an empty file is unfilled (B3).
- An unknown slot file gives `UnknownSlotFile` and the aspect name in the log (B2).
- The linter text has markers; the output source has none (B5).
- Missing defaults warn and use 0; missing shader declarations give `SchemaMismatch` (B7, B8).
- Changing a hint keeps the variant id (B11); changing the DXC version or the target changes it (B13).
- Too many instance-scope values give `TooManyInstanceSlots` for the target that is too small, and pass for the other (B12).
- The same template gives the attribute-based macro for Compatibility and the buffer-based macro for Advanced; a template that names an attribute directly is `TemplateInvalid` (B26).
- Block fields appear in declaration order; std140 offsets match fixtures; layout hash golden values (B17, B22).
- Source fields `Clock` and `ElementSize` are accepted; an unknown source is rejected (B18). A nested or array field is rejected (B19).
- A block over the limit gives `ArgsTooLarge` (B20). Five texture fields give `ArgsFieldUnsupported` (B21).
- A `Clock` field makes the package animated (B23).
- A template that declares `ui_args` is rejected (B17). A field named `arf_x` is rejected (B24).
- Variant id golden values.
One desktop integration test runs the real DXC. It is tagged, excluded from the web build and from the default run (default).

## Decisions
- Global ADRs followed: ADR-015, ADR-025, ADR-026, ADR-027, ADR-030.
- Open: Q-017 (template engine; jinja2cpp is the leaning, not decided).
- Not decided: the owner module of the argument asset (values edited in the inspector, read at run time). Needed before the rml_ui contract is finished.
- Module decisions (2026-12-19): the `ui_shader` is a template with a generated argument block; shader instance access is generated per target (renderer Q1). No ADR.
