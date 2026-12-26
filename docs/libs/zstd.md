# Lib: zstd

Rules for using the library, not why we chose it (see ADR). Status: candidate, verify.

**Source:** thirdparty/zstd (git submodule)
**Pinned:** not yet (to be set with the first spike, verify the version and tag)
**Status:** candidate        **Link:** bundles.md (Requirements), Q-028 (wasm size context)

## What we use it for
Compression method of every entry in a bundles archive (ZIP method 93), on all platforms. Used by bundles (reader, all platforms) and by cooker (writer). Decoding in web builds runs in wasm on the loop thread.

## Usage rules
- Do: use zstd only through minizip-ng's ZIP method 93 for archive entries. Bundles never calls the zstd API directly.
- Do: build the decoder in every release target that reads archives (web, desktop).
- Do not: add zlib or deflate decoding to the web build for archive entries (bundles B18).
- Do not: change the compression level per entry in the reader; the level is a writer setting in cooker.

## Minimal example
Not written. Written after the spike: one compressed entry read through minizip-ng on desktop and in a web build.

## Known pitfalls
- To be filled after the spike (wasm size of the decoder, decode time on the reference device).

## Build notes
- Static link on desktop, and in wasm on web (verify the emscripten build of the pinned version).
- Only the decoder is needed in the web build (verify whether the library can be built without the encoder to save size).

## Verified
Not verified. Candidate chosen in chat (2026-12-26). The version, the emscripten build and the decoder size are to be measured by a spike.
