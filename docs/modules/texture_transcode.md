# Module: texture_transcode

Contract only. Headers and .cpp files are written from this doc by an implementation agent.
Web only. Native builds do not link this module (ADR-041, ADR-042).
Limit: 300 lines.

## Requirements (from the human)
- Web textures are KTX2 files. They are transcoded to GPU block formats in one Web Worker (ADR-042). (confirmed 2026-12-31)
- Only the SIMD build of the basisu transcoder is shipped. Browsers without WASM SIMD are not supported. The shell checks the transcoder bytes with WebAssembly.validate before the game starts (ADR-042). (confirmed 2027-01-01)
- No separate wasm module for that check: the check reads the transcoder bytes that the game downloads anyway. (confirmed 2027-01-01)
- The unsupported-browser page is shell HTML text in English, neutral in tone. (decided 2027-01-01)
- A transcode failure shows the placeholder texture and logs one line per ResourceId (renderer B38, materials B18). (default, 2027-01-01)
- Dev web uses the same transcode path as release, reading KTX2 from `.cache/`. (default, 2027-01-01)
- Requests are queued. The caller marks a request urgent when the texture is needed for what is on screen. Any priority policy beyond that flag is framework logic, not the engine's. (default, 2027-01-01)
- The format chain per texture category is the one in ADR-042. (decided 2026-12-31)

## Purpose
Turns the KTX2 bytes of a web texture into the GPU block bytes that the device supports, inside one Web Worker. Owns the request queue on the loop thread, the worker protocol, and the write of transcoded blocks into `cache://`.
It is NOT the texture object (renderer, create_texture), NOT reading the KTX2 entries (bundles, resource_loader), NOT native textures (cooker, resource_formats), NOT the choice of the chain (ADR-042), NOT the transcoder itself (basisu, lib doc).

## Public API
- `TextureTranscoder`: one per process, created on the loop thread at startup with the build id and the device's Capabilities (renderer, archforge_render_types).
- `transcode(ResourceId, bytes ktx2, bool urgent)`: returns `Task<expected<TranscodedTexture, TranscodeError>>`. The bytes are moved in.
- `TranscodedTexture`: `view` (TextureView, resource_formats type, carrying width, height, mip count, role, sRGB flag, format and the block bytes) and `from_cache` (bool).
- `TranscodeError` (enum class): NoWorker, WorkerLost, Malformed, RoleMissing, UnknownRole, NoFormatInChain, Storage.

## Consumer summary
For resource_loader (the only caller) and the app at startup.
- Create one transcoder at startup on web, after Capabilities exist (B1).
- Pass the KTX2 bytes in. They are moved; the caller keeps no copy (B2).
- Mark a request urgent when the texture is needed for the frame in progress (B3).
- A successful result carries a TextureView for renderer's create_texture (B6).
- A failed result means: show the placeholder. The module does not retry by itself (B9).
- A cached result skips the worker (B7).
- Loop thread only.

## Threading model
Loop thread: the queue, the cache reads and writes (vfs), and delivery of results. Worker: one Web Worker, created by the shell page. It runs the transcoder only. Messages carry transferable buffers. No SharedArrayBuffer. The main wasm module has no threads and no transcoder (ADR-040, ADR-042).

## Behavior rules
- B1: One transcoder per process. A second creation is a check failure and returns the first one (default).
- B2: transcode moves the KTX2 bytes. The worker receives them by transfer, and the loop side never uses that buffer again (default).
- B3: Requests run in order. An urgent request goes ahead of queued non-urgent requests. A request that is running is not interrupted (default).
- B4: One request runs in the worker at a time (default).
- B5: The format is the first format of the texture's chain (ADR-042) that Capabilities reports. If the chain has none, the result is NoFormatInChain, and the worker is not called (default).
- B6: On success, the blocks are written to `cache://bundles/<build_id>/web/tex/<ResourceId hex13>.<format>` by one vfs write_file, before the result is delivered (bundles B29, ADR-026). If the write fails, the result is Storage and the blocks are still returned for this session (default).
- B7: If blocks for the chosen format are already in the cache, the result comes from the cache and the worker is not called (default).
- B8: The KTX2 bytes are dropped once the worker has answered, on success and on failure (default).
- B9: Any failure gives a TranscodeError. The caller shows the placeholder and logs one line per ResourceId (renderer B38, materials B18). There is no automatic retry (default).
- B10: A file whose header or key-value data is malformed gives Malformed. A file without the role key gives RoleMissing, and a role outside the closed set gives UnknownRole. These are read from the header, before the worker is called (default).
- B11: If the worker cannot be created or stops, pending requests fail with NoWorker or WorkerLost. The module never transcodes on the main thread, because the main module has no transcoder (ADR-042) (default).
- B12: The worker keeps the transcoder instance and the chain only. It holds no texture after it answers (default).
- B13: The shell validates the transcoder bytes before the game starts (ADR-042). This module runs only after that check passed (confirmed).
- B14: Results of cache hits and transcodes have the same TextureView shape (default).
- B15: In dev web, the KTX2 bytes come from `.cache/` through resource_loader, and go through the same path as release (default, 2027-01-01).
- B16: Blocks in the cache are removed with the build's cache (bundles B20) (default).
- B17: The chosen format depends only on the device's Capabilities, so a cached block stays valid in later sessions on that device (default).

## Design rules
- The chain tables are in one table in the module's source, copied from ADR-042. A change of a chain changes ADR-042 first.
- The category of a texture is the value of the KTX2 key-value entry `arf.role`, written by the cooker (cooker B15). Its values are the closed set: Colour, Orm, Normal, MaskRa, MaskR.
- The module reads the KTX2 header and key-value data. It does not read the mip data before the worker has it.
- Messages to the worker: init (the transcoder bytes and the chain as transferable buffer plus list), transcode (request id, bytes, format choice), and two replies: done (request id, format, block bytes, width, height, mip count) and error (request id, code).
- Request ids are increasing and are not reused while a request is pending.
- The worker script is part of the shell HTML. The shell fetches the transcoder bytes from the page origin, at the path `texture_transcoder.wasm` (default), validates them (ADR-042), and passes them to the worker.
- Calls from the wasm module to the page go through jsbridge (default).
- The module uses no operating-system call; the cache goes through vfs.
- Errors are returned, not checked, except a second creation (B1).
- Depends on bundles for the cache key function (bundles B29 says bundles owns the key).

## User messages
None. The unsupported-browser text is shell HTML, not a module message.

## Test strategy
doctest, `tests/texture_transcode_test.cpp` (ADR-010), compiled natively. The worker is replaced by a fake that holds requests and answers on demand. The fake records buffer ownership. The vfs is the in-memory fake.
- B2: after the call, the test's buffer is detached in the fake (moved), and the worker receives the same bytes.
- B3, B4: an urgent request sent after three normal ones runs second; only one request is in the fake worker at a time.
- B5: a table test over the chains of ADR-042 for both device profiles (desktop, mobile) and every role. Any unsupported chain gives NoFormatInChain without a worker call.
- B6, B7: the first transcode writes the cache file with the bundles key; the second call for the same id answers from cache with no worker call. A failing vfs write gives Storage and still returns the blocks.
- B8: the KTX2 bytes are released after the fake answers, on success and on failure.
- B9: a worker error yields the error; the test log holds one line per ResourceId when the caller logs.
- B10: a malformed header, a missing role key and an unknown role each fail before the worker is called.
- B11: a worker that stops before answering gives WorkerLost for every pending request. No transcode happens on the calling thread (the test checks that the fake is the only transcoder).
- B15: the dev path with a fake resource_loader gives the same result as the release path.
- Checked by hand, not in doctest: the real worker in a browser; the Nokia 5.4 transcode time of the first level (no number yet, constraints.md); a browser without WASM SIMD shows the unsupported page (B13).

## Decisions
- Global: ADR-035 (native payloads are not in this module), ADR-040 (one worker on web; no threads in the main module), ADR-041 (not linked in native builds), ADR-042 (web textures, chains, check, cache), ADR-025 (cache scheme), ADR-026 (atomic writes).
- Module decisions, 2027-01-01 (no ADR): the request queue is owned here (the caller is resource_loader); transfer protocol; cache writes on the loop thread; no main-thread fallback; role in KTX2 key-value data `arf.role`; the same path in dev and release.
- No open questions in this module. The transcode time of the first level is open until measured (constraints.md).

