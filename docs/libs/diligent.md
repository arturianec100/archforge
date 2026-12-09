# Lib: diligent

Rules for using the library, not why we chose it (see ADR-014, ADR-015).

**Source:** thirdparty/DiligentCore (git submodule, our fork; URL in .gitmodules)
**Pinned:** the commit in the superproject index (git submodule status thirdparty/DiligentCore); updated in the same commit that moves the submodule
**Status:** accepted        **Link:** ADR-014, ADR-015

## What we use it for
- The renderer device, contexts and pipelines on web (WebGL2) and desktop Linux (module: renderer, planned).
- Shader compilation is not done by Diligent's converter. DXC and SPIRV-Cross run offline at build time (ADR-015).

## Fork changes (re-apply them on every update)
The fork diff in the submodule is the list of truth. Three changes:
- CMake: pthread linking removed from two targets. Threads are not allowed (constraints.md).
- Code: `throw` replaced with `abort`. Logging through Diligent's logger is planned but NOT done yet, so today the abort is silent.
- Code: `std::basic_string<unsigned char>` replaced with `std::string` and `reinterpret_cast`. Newer emsdk rejects the former.

## Usage rules
- Do not expect exceptions. The build uses -fno-exceptions, and a throw in Diligent aborts (fork change).
- Do not add threads or pthread link options to Diligent targets for web.
- Shader source is HLSL. DXC expands macros before it compiles (ADR-015).
- On web, pass the SPIRV-Cross output (GLSL ES 300) to the device. The browser never compiles HLSL.
- Diligent's own dependencies (glslang, SPIRV-Cross, DirectXShaderCompiler, volk, and others in ThirdParty) are used only through Diligent's build. They are not our libraries and are not listed in libs/README.md.

## Shader pipeline (ADR-015)
- Targets Vulkan and GLES: HLSL, DXC to SPIR-V.
- Web (GLES): SPIR-V to GLSL ES 300 through SPIRV-Cross, offline at build time.
- The output is generated source, not a runtime dependency.
- HLSL2GLSLConverterLib is not used.

## Known pitfalls
- Exception path turns into a silent abort (fork change). The crash has no message until logging is added.
- Newer emsdk rejects `std::basic_string<unsigned char>` (fork change).
- The fork's `reinterpret_cast` between string types: works with char types in practice, not guaranteed by the standard. Check each use when updating.

## Build notes
- Native and emscripten builds, CMake + Ninja. Take the compile and link flags from compile_commands.json or ninja -t commands in the build directory, not from memory.
- Spike link flags, debug build (for reference, not a release setting): -sMAX_WEBGL_VERSION=2, -sALLOW_MEMORY_GROWTH=1, -sINITIAL_MEMORY=32MB, -sENVIRONMENT=web.

## Verified
- 2026-12-03/04, spike by the human, emscripten, debug build: triangle and textured quad drawn in the browser. wasm raw 587K (SDL with GL clear) vs 738K (with Diligent): +151K raw. Brotli 130K vs 179K: +49K.
- Same spike: module start 198.3 ms. Device not stated. This is not M3.
- Unverified: release sizes (-O2 or -Os, brotli -q 11); M2 with real assets; M3 on Nokia 5.4; rendering on native desktop; compatibility of the fork with -fno-rtti; DXC and SPIRV-Cross output on our real shaders in WebGL2; which copy of DXC and SPIRV-Cross the build uses (Diligent ThirdParty or Vulkan SDK).
