# Module: shader_gen

Contract only. Headers and .cpp files are written from this doc by an implementation agent.
Offline tool: linked by the cooker and the editor only. No game build contains it.
Limit: 200 lines.

## Requirements (from the human)
- Offline only. No game build links this module. (confirmed)
- Generates HLSL for Surface material variants from aspects and a template, for each target and each quality tier. (confirmed)
- Generates the HLSL of ui_shader from its template and its ArgStruct. The ui_shader definition is a material kind in materials; this module holds the template and generates the code. (confirmed, 2026-12-25)
- The argument block is generated from the ArgStruct. The shader text never declares it by hand. (confirmed, 2026-12-19)
- Instance data access is generated per target. Templates never write it by hand. (confirmed, 2026-12-19)
- DXC runs as an external program (official binary, pinned version and SHA-256). SPIRV-Cross is linked as a library, the version in DiligentCore/ThirdParty. Both run only in the editor and the cooker. No game build contains them. (confirmed 2026-12-25; tool choice decided 2026-12-31)
- Template engine: jinja2cpp (Q-017, decided 2026-12-25). (confirmed)
- Aspects are text folders. Engine defaults are in res://engine/aspects/, game aspects in game assets. (confirmed, S-1)
- Tool versions are not part of the variant id. The cooker's cache key holds them. (decided 2026-12-25)
- The parameter list of a material schema is data (Q-036, option A): shader_gen builds the ParamEntry list from aspect defaults and writes the MaterialSchema through save_resource (ADR-037). (decided 2026-12-27)
- ShaderPackage is a cooked binary format of renderer (ADR-032): shader_gen writes it through renderer's write function, not through the Resource path. (decided 2026-12-27)
- Lighting, shadows and post-processing are aspects. Their strategic choices (the light window function, the tone curve operator, the bloom on/off, the shadow kind) are variants. Their numeric values are parameters. (decided 2026-12-25, ADR-033)

## Purpose
Offline generation of shader source from aspects, templates and argument structs, for each target and quality tier. Running the external compilers and translators. Reflection of the results. Building ShaderPackage and MaterialSchema values and saving them through renderer's and resource's write functions.
It is NOT runtime loading (renderer, materials), NOT material definitions or values (materials), NOT GPU objects (renderer), NOT the cooker's scanning, caching, AssetId assignment and job order (cooker, not yet designed), NOT game ArgStruct declarations (game code), NOT the VariantTable (cooker), NOT the editor UI.

## Public API
- AspectFolder: one aspect folder. File names are slot names (Design rules). Each aspect has a defaults.json with the parameters it declares.
- Template: id, version and text. Rendered through TemplateEngine, an interface over jinja2cpp.
- generate_variant(VariantKey, aspect folders, BackendKind, pass kind): returns GeneratedSource: HLSL text, slot map, parameter list and linter text.
- compile_variant(GeneratedSource, CompileSettings): returns VariantOutput: a ShaderPackage value (renderer type) and a MaterialSchema value (materials type, with params, layout_hash; package is left empty for the cooker to set, B38).
- UiShaderSource: template text of a ui_shader, its source files, entry points, the name of its ArgStruct and build settings. Material Ui definitions (materials) name it by id.
- ArgStruct: read through reflection from the game's registration. Fields have a name, a type and annotations (range, category, source). Types: float, int32_t, bool, Vector2, Vector3, Vector4, Color, enum (stored as int32_t), texture. Nested structs and arrays are not types.
- generate_args_block(ArgStruct): HLSL cbuffer ui_args, std140 offsets and the 32-bit layout hash.
- generate_light_block(): HLSL cbuffer for the frame light block (32 entries, renderer B41), its std140 offsets and the 32-bit layout hash. Generated once for the lighting aspect.
- compile_ui_shader(UiShaderSource, ArgStruct, CompileSettings): returns VariantOutput for one target.
- write_outputs(VariantOutput, AssetId, output folder): writes the package through renderer's write function and the schema through resource's save_resource. Both files are named by their AssetId (ADR-036).
- CompileSettings: target (Compatibility or Advanced), argument block size limit (from config render.arg_block_max_bytes), and the paths of the external tools.
- ShaderCompiler: interface over the external programs. Tests install a fake.
- GenError (enum class): UnknownSlotFile, SchemaMismatch, CompileFailed, TemplateInvalid, TooManyInstanceSlots, ArgsTooLarge, ArgsFieldUnsupported, ArgsNameReserved, LightLayoutMismatch, WriteFailed.

## Consumer summary
For the cooker and the editor, which run this module offline.
- generate_variant and compile_variant give a package and a schema for one Surface variant, one pass kind, one target and one quality tier (B1, B13, B31).
- compile_ui_shader needs the ArgStruct, which the cooker and the editor obtain by running the game's reflection registration (B16).
- The argument block and the light block are generated, never written by hand. Their layout hashes are stored in the package and in the schema (B17, B22, B32).
- The variant id depends on VariantKey, pass kind, target and quality tier (B13). Tool versions belong to the cooker's cache key.
- write_outputs is the only way outputs reach disk (B25). The cooker assigns AssetIds and sets the package AssetId in the schema before the schema is written (B38).
- Errors come back as GenError values. The log names the aspect, the template, the target or the field.
- Game code never calls this module. It reads packages through renderer and schemas through materials.
- Threading: one thread per run. Each external tool runs as a child process, one at a time (B27).

## Threading model
Offline tool. One thread per run. External tools run as child processes, one at a time. Not used by a game build, and never called from a game's loop thread.

## Behavior rules
- B1: generate_variant reads only the aspect folders and the template it is given.
- B2: An aspect file whose name is not a slot name gives UnknownSlotFile. The log names the aspect.
- B3: An empty slot file is valid and leaves the slot unfilled.
- B4: The template sets the slot order. Fragments in one slot follow the aspect order of the material.
- B5: The linter text marks each aspect's code with BEGIN and END lines. The shader output has no markers.
- B6: Compiler and translator errors are reported as the tool produced them. They are not mapped to aspects.
- B7: A parameter declared by the shader and missing from defaults.json is a warning, and its value is 0 of the kind the shader declares.
- B8: A defaults.json entry with no shader declaration gives SchemaMismatch.
- B9: A defaults.json value whose kind differs from the declared type gives SchemaMismatch. The kinds are the closed set of reflection (ValueKind): Float, Int32, Bool, Vector2, Vector3, Vector4, Color, TexturePath.
- B10: An unknown key in a defaults entry gives SchemaMismatch.
- B11: Hints and ranges do not change the variant id.
- B12: Instance-scope values that do not fit instance_data_bytes of the target give TooManyInstanceSlots. The check runs for each target the build contains.
- B13: The variant id is a hash of VariantKey, pass kind, target and quality tier. Compiler versions and flags are not part of it. The cooker's cache key holds them.
- B14: The template version is part of VariantKey. Changing the template bumps it.
- B15: The editor writes the linter text and never reads it back.
- B16: compile_ui_shader reads only its source, its template and its ArgStruct. It reads no aspect and no Surface template.
- B17: The argument block lists the ArgStruct fields in declaration order, with std140 layout. A template that declares a block named ui_args gives ArgsNameReserved.
- B18: Source fields are filled by the engine and never stored: Clock (float, seconds) and ElementSize (float2, pixels). Any other source gives ArgsFieldUnsupported.
- B19: Nested structs, arrays and types not listed in Public API give ArgsFieldUnsupported.
- B20: A block larger than the limit in CompileSettings (render.arg_block_max_bytes, 512 by default) gives ArgsTooLarge.
- B21: Texture fields stay out of the block. Each becomes a texture and a sampler outside it, bound per draw. More than four give ArgsFieldUnsupported.
- B22: The package and the schema store the block layout and its 32-bit layout hash. materials compares the schema hash with the package hash (materials B23).
- B23: A ui_shader with a Clock field gives an animated package (materials B24).
- B24: A field name that is an HLSL reserved word, or starts with arf_, gives ArgsNameReserved.
- B25: Outputs reach disk only through write_outputs: the package through renderer's write function, the schema through resource's save_resource. Both write whole files (ADR-026). shader_gen never writes a file of its own format.
- B26: One macro per target reads the i-th vec4 of the current instance, arf_instance_vec4(i). A template that names an attribute or a buffer gives TemplateInvalid.
- B27: DXC runs as a child process. Its SHA-256 is checked before the first run; a mismatch or a missing executable gives CompileFailed with the message in the log, and nothing runs. A non-zero exit gives CompileFailed with the tool's message. SPIRV-Cross is called in-process; its errors give CompileFailed. DXC runs one at a time (default; decided 2026-12-31).
- B28: A target that fails writes nothing. A package is written only when every requested payload exists (default).
- B29: A template error names the template and the line. An aspect error names the aspect and the line (default; Q-017 condition).
- B30: A depth-only variant is generated for each Surface whose blend is Opaque or AlphaCut. It has the vertex stage of the lit variant (the same vs_main_body, so vertex displacement matches), and a pixel stage that writes nothing to a colour target. For AlphaCut it discards when arf_out_color.a is below the cutoff. A Surface with AlphaBlend gets no depth-only variant. An aspect that writes UAV resources or has side effects in the pixel stage gives TemplateInvalid for the depth-only variant, naming the aspect.
- B31: Aspects write their pixel output only to arf_out_color (float4, linear HDR colour and alpha). The lit template writes SV_Target0 from it. An aspect that writes SV_Target directly gives TemplateInvalid.
- B32: The frame light block is generated from the lighting aspect's light layout (32 entries, renderer B41). Its layout hash is stored with the package. A lighting aspect whose light block differs from the frame block gives LightLayoutMismatch.
- B33: Light window function and tone curve operator are strategic: each is a template choice in the lighting or post aspect, and a different choice is a different variant. Their numeric parameters are materials parameters or PostSettings values and do not change the variant (ADR-033).
- B34: Bloom on/off is strategic. A bloom-off build of the composition shader has no bloom sampling code; it is a separate variant of the post pass (ADR-033).
- B35: Shadow kind is strategic: the lit variant samples the shadow map only when the shadow aspect is included. Without shadows the variant has no shadow sampling code.
- B36: The ParamEntry list of a schema is built from the defaults of the aspects, in aspect order and then declaration order (defaults.json order). Each entry has a name, a ValueKind, a default of that kind, and the hints and limits the aspect gives (decided 2026-12-27).
- B37: A schema entry's offset is its std140 offset in the argument block (Surface material scope) or in the instance block (instance scope). The layout hash is the hash of the ordered (name, kind, offset) list.
- B38: The cooker sets MaterialSchema.package to the AssetId it assigns to the ShaderPackage. shader_gen leaves that field empty. write_outputs refuses to write a schema whose package is empty (WriteFailed).
- B39: write_outputs returns WriteFailed when a write fails. Files already written for the same call stay; the cooker removes them (default).

## Design rules
- Slot file names, used by the template in this order:
  - common: common_macros_decl, common_types_decl, common_fns_decl, common_uniforms
  - vertex: vs_macros_decl, vs_types_decl, vs_fns_decl, vs_in_fields, vs_out_fields, vs_uniforms, vs_main_body
  - fragment: ps_macros_decl, ps_types_decl, ps_fns_decl, ps_in_fields, ps_out_fields, ps_uniforms, ps_main_body
- main() and the structs between stages are written by the template, not by an aspect.
- Only low-level slots exist. Lighting is an aspect that writes ps_main_body, and writes arf_out_color (B31).
- The instance macro of B26 is declared in common_macros_decl for each target. Compatibility declares attribute inputs at slots 8 to 11; Advanced declares the storage buffer. The generator writes them; aspects never do.
- ui_shader vertex inputs are standard: uv (float2, TEXCOORD0) and colour (float4, premultiplied gamma, COLOR0).
- The argument block is a cbuffer named ui_args with an explicit register for PerInstance (renderer B26).
- The frame light block is a cbuffer bound PerFrame (renderer B41). Only the lighting aspect reads it.
- Texture fields become tex_<field> and samp_<field>, bound per draw.
- Source fields are read-only in the inspector.
- Keys and HLSL access are different things. A schema key is aspect_property (for example hit_flash_strength): unique in the schema, and the name set_param uses. Fields of an ArgStruct have no aspect prefix, so their key is the field name. HLSL access such as some_struct.property is generated code and is never a key. The generator maps keys to HLSL. Templates never build key names.
- Macro and symbol names belong to the aspects. The generator does not check collisions.
- Each resource is bound explicitly by frequency (PerFrame, PerPass, PerInstance). Automatic binding is not used.
- Macros are expanded by DXC before compiling.
- Template engine: jinja2cpp behind TemplateEngine. An own generator with named slots replaces it only if jinja2cpp causes problems that are hard to fix (decided 2026-12-25).
- Aspect folders: res://engine/aspects/ for engine defaults, and the game's aspect folder (default rendering/aspects/, set in project settings).
- Compilation: DXC turns HLSL into SPIR-V. SPIRV-Cross turns SPIR-V into GLSL 330 core for desktop and GLSL ES 300 for web. SPIR-V for Advanced comes later. Payloads are produced for the target in CompileSettings (ADR-015). The cooker checks the SHA-256 of the DXC binary before each run. A test checks that SPIRV-Cross reads the SPIR-V version written by the pinned DXC.
- No WGSL output (ADR-015).
- The linter file goes to a git-ignored subfolder of the project and is overwritten on each run.

## User messages
None.

## Test strategy
Tests use doctest (ADR-010) in tests/shader_gen_test.cpp. Fakes: a ShaderCompiler fake that returns canned bytes and errors; a fake resource save function that records the values it receives; fixture aspects, templates and an ArgStruct in tests/fixtures/shader_gen/. The write function of renderer runs against the in-memory vfs fake.
- Each file maps to its slot. An empty file is unfilled (B3). An unknown slot file gives UnknownSlotFile and the aspect name (B2).
- The linter text has markers, the output has none (B5).
- Missing defaults warn and use 0 of the declared kind (B7). A missing shader declaration and a kind mismatch give SchemaMismatch (B8, B9). An unknown key gives SchemaMismatch (B10).
- ParamEntry list order and kinds match the aspect order (B36). Offsets equal the block offsets, and the layout hash changes when an offset changes (B37).
- A hint change keeps the variant id (B11). A target, pass kind or quality tier change changes it (B13). Golden variant id values.
- TooManyInstanceSlots for the small target and not for the large one (B12).
- The same template gives the attribute macro on Compatibility and the buffer macro on Advanced. A template that names an attribute gives TemplateInvalid (B26).
- Block fields in declaration order, std140 golden offsets, golden layout hash (B17, B22). The light block golden offsets and hash (B32).
- Source fields Clock and ElementSize are accepted; an unknown source is rejected (B18). Nested and array fields are rejected (B19).
- A block over the limit gives ArgsTooLarge (B20). Five texture fields give ArgsFieldUnsupported (B21).
- A Clock field makes the package animated (B23). A template that declares ui_args gives ArgsNameReserved (B17). A field named arf_x is rejected (B24).
- A missing executable and a non-zero exit give CompileFailed with the message (B27). A failed target writes nothing (B28).
- A template error names the template and the line (B29).
- Depth-only variant: an Opaque surface gives one; an AlphaBlend surface gives none; an AlphaCut variant discards below the cutoff; the depth-only payload is smaller than the lit payload (B30). An aspect with a UAV write gives TemplateInvalid naming it (B30).
- An aspect that writes SV_Target directly gives TemplateInvalid (B31).
- A lighting aspect with a different light layout gives LightLayoutMismatch (B32).
- A bloom-off composition variant has no bloom sampling code (B34). A shadow-free lit variant has no shadow sampling code (B35).
- write_outputs writes through the renderer and resource functions only (B25). An empty package field in the schema gives WriteFailed and writes nothing (B38). A failed second write reports WriteFailed (B39).
- One desktop integration test runs the real DXC and SPIRV-Cross. It is tagged, and excluded from the default run and from web builds.

## Decisions
- Global ADRs followed: ADR-015, ADR-025, ADR-026, ADR-027, ADR-030, ADR-032 (ShaderPackage keeps renderer's format), ADR-033, ADR-034, ADR-036 (output names are AssetIds), ADR-037 (MaterialSchema is a Resource).
- Module decisions, 2026-12-25 (no ADR): the ui_shader definition is a materials kind and its template text is here (variant B); Q-017 is closed as jinja2cpp; the compilers are external programs (ADR-015, amended); the variant id excludes tool versions; depth-only variants are generated automatically from the lit template (B30); the light window function, tone curve operator and bloom on/off are variant choices.
- Module decisions, 2026-12-27 (no ADR): the parameter list is data built here (Q-036 option A, B36); the package AssetId is set by the cooker (B38); the VariantTable is written by the cooker, not here.
- Ui argument values are MaterialInstance values in materials (2026-12-25). The question of the owner is closed.
- The cooker owns the cache key, including tool versions, and the AssetIds of its outputs (not yet written).
