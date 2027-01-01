# Lib: basisu

Rules for using the library, not why we chose it (see ADR).

**Source:** https://github.com/BinomialLLC/basis_universal (Apache-2.0 per its README; vendored parts keep their own licences, verify)
**Pinned:** v3.0 tag (verify; the commit is written when the submodule is added at thirdparty/basisu)
**Status:** accepted        **Link:** ADR-042, ADR-035

## What we use it for
- Cook (module cooker, archforge-headless): PNG and JPEG decoding through its built-in decoders, KTX2 writing with UASTC LDR 4x4 and ETC1S, the normal map mode for Normal textures, and raw-raster encoding to BC7, BC5 and BC4 for native textures (ADR-035, ADR-042).
- Web transcoding (module texture_transcode): the transcoder only, built as the SIMD-only module, run in the Web Worker (ADR-042).
- Not used: the `.basis` container, the XUASTC, XUBC7 and ASTC encoders, HDR modes, the command-line tools, the Rust, C# and Python parts, the WebGL demos and the shader deblocking demos.

## Usage rules
- Use the C++ encoder and transcoder APIs. The C API is not used. (default)
- The web transcoder is the SIMD-only variant: no threads and no WASM64 (decided 2027-01-01). Its build is one wasm file, `texture_transcoder.wasm`.
- Call the transcoder initialisation once per process with the explicit SIMD flag set. Upstream made this flag mandatory in 3.0 (verify the exact function).
- Compile basisu's targets without -ffast-math and with -ffp-contract=off. This is the ADR-020 exception (2027-01-02).
- The encoder gets the thread count of the workers module (ADR-040). basisu creates no second pool of its own beyond that count (verify the API for this).
- Output with any thread count must equal the single-thread output. Upstream says so (determinism self-test); our check is cooker B28 and B30.
- The encoder is linked only into archforge-headless and the editor. It never enters a web build or a portal game (ADR-041, ADR-042).
- Channel layout of MaskRa (R in R, A in G) is set through the channel options. The cooker checks the decoded result (cooker B19, Q-044).
- zstd: basisu vendors zstd. Compile zstd/zstddeclib.c as C. The web build does not need zlib: ZIP entries use only stored and zstd methods (bundles, verify).

## Minimal example
Not written by the architecture chat (rule 7 of its brief: no code). The implementation agent adds it after the pin is verified.

## Known pitfalls
- Upstream says never to build the transcoder with -ffast-math. ADR-020 requires -ffast-math in every build, so basisu's targets are exempt (ADR-020, 2027-01-02). Symptom if the exemption were missing: none measured. Risk: transcode results differ between builds.
- The transcoder needs the explicit SIMD flag at init. Calling it without the flag is a breaking change in 3.0 (upstream README). Symptom: wrong path or a crash. Fix: always pass the flag.
- Decoders for PNG and JPEG pull in more code. The cooker uses them; the transcoder build does not, and must not.
- Upstream reports the Ryzen 7950X numbers only for its own encoders; our numbers are unknown until measured on the author's CPU.

## Build notes
- Upstream flags for the standalone transcoder: -O2 -DNDEBUG -std=c++17 -fno-strict-aliasing -ffp-contract=off, plus -msse4.1 on x86 (upstream README, verify on each toolchain).
- Emscripten: the SIMD-only variant of the transcoder (upstream target `basis_transcoder_simd`; verify the name in our pinned tag). Upstream reports 1,928,697 bytes raw and 757,384 bytes gzip for that variant (upstream README, verify on our flags). The measured size is the number that counts; constraints.md keeps the start budget.
- Exceptions: verify whether the library builds with -fno-exceptions, since ADR-009 requires no exceptions.
- CMake names are proposals: the thirdparty adapter defines `basisu_encode` (cooker) and `basisu_transcode_simd` (texture_transcode, web only). The names are set in one place.

## Verified
- Facts about formats, variants, sizes, flags and determinism are taken from the upstream v3.0 README, dated 2027-01-01. None of them is verified by us yet. Each item above marked verify is still open.

## Decisions
- ADR-035 (native payloads from basisu), ADR-041 (encoder not in the editor-free executable's web path; headless has it, no graphics library), ADR-042 (web transcoder and KTX2 writing).
- ADR-020 exception for basisu's targets (2027-01-02; closes Q-046). No open questions in this lib.

