# Module: bundles

Contract only. Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Typical features, all needed: a packed archive reader, chunks split by bundle, a background download queue with progress, and persistence of downloaded chunks in `cache://`. Exotic features: none. (confirmed)
- Archive format: ZIP, one entry per payload, every entry compressed with zstd (ZIP method 93), no other method. Reader and writer through minizip-ng on web and desktop. (confirmed)
- Entries are read one at a time. The whole archive is never read into memory. (confirmed)
- Entry names are ResourceIds in 13 lowercase hex digits, with no extension (ADR-036). These names are internal: game code never sees them. (confirmed 2026-12-27)
- bundles returns bytes by ResourceId. It does not resolve paths: resource_loader turns a path into a ResourceId. (confirmed 2026-12-27)
- Targets: a build holds the payloads of its targets. Web builds hold web_s3tc, web_astc and web_etc2 payloads; the desktop release holds native_bc7 only. Each chunk and each archive belongs to one target (ADR-035, ADR-036). (confirmed 2026-12-27)
- The target is chosen once at startup by the app and given to bundles as an argument. On web the order is S3TC, then ASTC, then ETC2, decided by capabilities (default; implemented by the app). (default, 2026-12-27)
- The Manifest is a Resource (ADR-037): tag `bundles.manifest`, version 1. It holds the build id, the table of paths (ResourceId to path) and one plan per target. (confirmed 2026-12-27)
- Web: the manifest is JSON in the shell HTML, read once at start. The HTML carries the plans of every target the build ships, so one HTML serves every device. Its size is part of the start budget and is measured before the first web release. (confirmed 2026-12-27)
- Desktop release: the manifest is a CBOR entry `manifest.res` in the archive, as every release Resource file is CBOR (resource_loader B24). (decided 2026-12-27)
- Desktop release: one archive holds the native_bc7 payloads and the `manifest.res` entry. (confirmed)
- Desktop: archive reads and decoding run on the io thread. A decoding thread pool comes later. (confirmed)
- Web: chunks are downloaded only through the `remote://` scheme of vfs. bundles makes no network calls itself. (confirmed)
- Web: the CDN serves brotli or gzip. Range requests and CORS are not relied on. (confirmed)
- Web: each downloaded chunk is stored in `cache://` as its ZIP bytes, per build and target. Decompressed records in IndexedDB: Q-029. (confirmed)
- Dev builds do not use bundles. resource_loader reads the cooked payloads of the current target from `.cache/` (ADR-036). (confirmed 2026-12-27)
- The chunk membership of each resource is decided by the cooker. The rule is open (Q-035). bundles reads the membership and does not decide it. (decided 2026-12-27)
- Unseen 1 (a read that misses an unloaded chunk promotes it to urgent and waits) is in the contract. Unseen 2 and 3 are not in v1: Q-030, Q-031. (confirmed)
- When a new build starts, caches of old builds are removed. Caches of the same build for other targets stay. (confirmed; default for the second part)

## Purpose
The release transport for cooked and Resource payloads: reads entries by ResourceId from one archive on desktop, and from chunks downloaded to `cache://` on web. Holds the Manifest type and the download queue.
It is NOT paths and names (resource_loader), NOT slots and object ownership (resource_loader, ADR-039), NOT the choice of target (the app), NOT chunk membership (cooker, Q-035), NOT payload formats (resource_formats, renderer), NOT the cooker's writing of archives, NOT the Resource file format (resource).

## Public API
- `Manifest` (Resource, tag `bundles.manifest`, version 1). Fields: `build_id` (string); `paths` (map from ResourceId to its `res://` path; read by resource_loader only); `plans` (map from Target to TargetPlan).
- `TargetPlan` (plain aggregate): `start_chunk` (chunk name); `chunks` (sequence of ChunkInfo).
- `ChunkInfo` (plain aggregate): `name` (chunk name); `bytes` (size of the ZIP file, uint64_t); `resources` (sequence of ResourceId held by the chunk).
- `Target` (enum class): NativeBc7, WebS3tc, WebAstc, WebEtc2 (ADR-035, ADR-036).
- `open_web(manifest, base_url, target)` and `open_archive(native_path, target)`: return `expected<Bundles, BundlesError>`. `open_web` takes the manifest the resource module parsed from the shell HTML. `open_archive` reads `manifest.res` through the resource module and checks the plan of the target. Each call starts the backend for its platform.
- `Bundles`: `read(ResourceId)` returns `Task<expected<std::vector<std::byte>, BundlesError>>`: the decompressed bytes of one entry. `contains(ResourceId)` answers from the plan of the target.
- `ChunkQueue` (web): `request(name, priority)` with priority `Background` or `Urgent`; `cancel(name)`; `state(name)` returns `NotStarted`, `Downloading`, `Cached` or `Failed`; `done_bytes()` and `total_bytes()`.
- `BundlesError` (enum class): `BadManifest`, `UnsupportedTarget`, `NotInPlan`, `DownloadFailed`, `Corrupt`.

## Consumer summary
For resource_loader (the only caller of `read`) and the app at startup.
- `open_web` and `open_archive` are called once at startup, with the target the app chose (B1, B24).
- A manifest that is malformed, has no plan for its target, or places one resource in two chunks is refused as a whole (B2).
- `read` of a resource whose chunk is not cached waits for that chunk (B9). A failed download makes the read fail with `DownloadFailed` (B12).
- `contains` answers from the plan and never downloads (B10).
- A ResourceId that is not in the plan gives `NotInPlan` (B3). resource_loader maps the errors to its own (B13).
- Use `request(Background)` to prefetch and `request(Urgent)` for what is needed next (B7). The queue runs on the loop thread.
- Progress is counted per finished chunk, not per byte (B8).
- bundles does not use the paths of the manifest (B25). Chunk names and the chunk layout are not visible to callers.

## Threading model
- Loop thread: the open functions, the queue, progress, `read`, `contains`, and the Tasks they produce.
- Web: downloads and cache writes complete on the loop thread (vfs `remote://` and `cache://`).
- Desktop: archive calls run on the eventloop io thread, one at a time; results return to the loop thread (B17).
- bundles creates no thread of its own.

## Behavior rules
- B1: `open_web` and `open_archive` are called once per process. A second call is a caller violation: check logs it and the call returns empty; the first open stays.
- B2: A manifest is refused as a whole with BadManifest when: its build id is empty; a chunk name breaks the grammar of Design rules; `start_chunk` of a plan is not among its chunks; a ResourceId appears in two chunks of one plan. A missing plan for the requested target gives UnsupportedTarget. Nothing is opened and nothing is removed from `cache://` (default).
- B3: A ResourceId that is not in the plan of the target gives NotInPlan (default).
- B4: A chunk is at `remote://b<build_id>/<name>.zip`. The URL has no query string (confirmed).
- B5: A downloaded chunk is stored at `cache://bundles/<build_id>/<target>/<name>.zip`, as the downloaded ZIP bytes, with one `write_file` (ADR-026). The target is part of the key (ADR-036).
- B6: A download whose size differs from `bytes` in the plan fails with `DownloadFailed` and writes nothing (default).
- B7: `request(Urgent)` moves a chunk ahead of queued `Background` chunks. It does not stop a download in progress (default).
- B8: `done_bytes()` sums the sizes of chunks in state `Cached`. `total_bytes()` sums the sizes of all chunks of the target. Progress is not reported inside a chunk (default).
- B9: A `read` of a resource whose chunk is not `Cached` requests that chunk as `Urgent` and waits for it (confirmed). Cancelling the caller's read does not cancel the chunk download, which other reads may wait for.
- B10: `contains` answers from the plan of the target and never downloads (default).
- B11: When a cached chunk is missing (vfs `NotFound`, vfs B11), its state becomes `NotStarted`, and the read that found it missing requests it again as `Urgent` (default).
- B12: A failed download sets state `Failed`. A read waiting for that chunk fails with `DownloadFailed`. There is no automatic retry; a new `request` retries (default).
- B13: Errors are mapped by resource_loader, not by bundles: `NotInPlan` becomes `NotFound`; `DownloadFailed` becomes `Io`; `Corrupt` becomes `Corrupt`.
- B14: On web, at most one chunk's bytes are held in wasm memory at a time. A read from another chunk releases the held bytes first (default).
- B15: A `read` decompresses only the requested entry (confirmed).
- B16: Desktop: the archive is opened once. Its central directory is read at open; each entry is read by seeking (confirmed).
- B17: Desktop: archive calls run on the io thread one at a time (default).
- B18: Every entry is zstd (method 93). An entry with another method is `Corrupt` (confirmed).
- B19: A CRC32 mismatch of an entry, or a ZIP structure that cannot be read, is `Corrupt`. On web the chunk is removed from `cache://` and its state becomes `NotStarted`. On desktop the read fails and the archive stays open (default).
- B20: Cache cleanup runs after `open_web` accepts the manifest. It removes every folder under `cache://bundles/` whose name is not the `build_id`, recursively. Folders of the same build for other targets stay (confirmed; ADR-036).
- B21: A cleanup that fails (quota or io) does not stop the start; it is logged at warn level (default).
- B22: removed (bundles has no vfs backend and no write call).
- B23: Dev builds do not call `open_web` or `open_archive`. resource_loader reads `.cache/` (confirmed 2026-12-27).
- B24: The target is an argument of the open functions. bundles never chooses a target and never reads capabilities (default).
- B25: bundles does not use `paths` of the Manifest. Paths are used by resource_loader only (resource_loader B23) (default).
- B26: Which chunk holds a resource is written in the plan by the cooker. bundles only reads it. The rule for choosing the chunk is open (Q-035).
- B27: A desktop archive holds the native_bc7 payloads and `manifest.res`. A ResourceId missing from the archive gives `NotInPlan` (default).

## Design rules
- Manifest file forms: web, the shell HTML holds a `<script type="application/json" id="arf-manifest">` element with the JSON of the Manifest. The writer replaces `</` with `<\/`, which is valid JSON. Desktop, the archive holds the CBOR of the Manifest as entry `manifest.res`. Dev, bundles is not used.
- The Manifest's bytes are produced and parsed by the resource module (ADR-037). bundles has no format of its own.
- ResourceIds in the manifest are plain unsigned 64-bit numbers, below 2^52 (ADR-036; serialization B19). The `paths` values are `res://` paths (ADR-025).
- Archive entry names are the 13-digit lowercase hex form of the ResourceId, with no extension (ADR-036). Entry names of a target's payloads are unique within the archive.
- Chunk names: ASCII letters, digits, `_` and `-`. The file is `<name>.zip`. A name that breaks this grammar is BadManifest (B2).
- Chunk URLs are relative to the `remote://` base, which is the origin of the page. A chunk on another origin is not supported (default).
- `bytes` of a chunk is the size of its ZIP file.
- minizip-ng is built with zstd and without deflate (verify). If its build needs zlib on web, Q-028 applies.
- The web queue reads through vfs `remote://` and writes through vfs `cache://`. It never calls fetch or IndexedDB directly.
- Desktop archive: the native path is given by the app. Default: `res.zip` next to the executable. The archive is opened through minizip-ng's file stream on that path. This is the only access to a native file outside the vfs native backend (default; desktop release only).
- The size of one decompressed entry is the limit of one `read`.
- The cooker checks that each resource appears once per target plan. bundles trusts the check and still refuses a violating manifest (B2).
- The manifest in the shell HTML grows with the number of resources, targets and paths. It is part of the start budget (constraints.md); the size is measured before the first web release.

## User messages
None.

## Test strategy
doctest, one file `tests/bundles_test.cpp` (ADR-010). Fakes: vfs `MemoryVfs`, vfs `FaultInjectingVfs`, a fake `remote://` backend that serves bytes from memory, a fake Resource reader that returns fixture manifests, and a test-only ZIP writer (minizip-ng) that builds archives in memory with zstd entries.
- Manifest: a valid manifest opens; an empty build id, a bad chunk name, a `start_chunk` not in the chunks, and a resource in two chunks each give BadManifest (B2); a target with no plan gives UnsupportedTarget (B2).
- A ResourceId not in the plan gives NotInPlan (B3). `contains` answers from the plan with no downloads (B10).
- Queue states `NotStarted` to `Downloading` to `Cached`; a size mismatch gives `Failed` and writes nothing (B6, B12).
- Cache key contains the build and the target (B5). Cleanup removes other build folders and keeps other targets of the same build (B20); a cleanup failure only logs (B21).
- Urgent read: a read that misses waits, then completes after `FakeLoop` turns; the chunk is requested as `Urgent` (B9); `Urgent` runs ahead of queued `Background` chunks (B7). A cancelled read leaves the chunk download running (B9).
- Progress: `done_bytes()` counts only `Cached` chunks (B8).
- A cache `NotFound` resets the state and requests the chunk again (B11).
- A flipped byte gives `Corrupt` and removes the chunk from cache (B19); a non-zstd entry gives `Corrupt` (B18).
- Archive: reading one entry from a multi-file archive leaves the other entries unread; a counting test stream shows only the requested entry was read (B15, B16). A ResourceId missing from the archive gives NotInPlan (B27).
- A second open is a violation: the check fails and the first open stays (B1).
- Checked by hand, not in doctest: a real CDN response (brotli, no Range); IndexedDB quota on the Nokia 5.4; a desktop release with a real archive on Linux; the wasm size of minizip-ng with zstd (Q-028 context); the size of the manifest in the HTML with a realistic resource count and paths.

## Decisions
- Global: ADR-025 (scheme `remote://`), ADR-026 (atomic writes), ADR-027 (versions per type; the manifest's version is its own), ADR-035 (targets and payloads), ADR-036 (ResourceId names, targets, cache key, cleanup), ADR-037 (the Manifest is a Resource), ADR-039 (slots and holders are in resource_loader).
- Open: Q-028 (wasm size of sdl_image and zlib), Q-029 (decompressed records in IndexedDB), Q-030 and Q-031 (not in v1), Q-035 (chunk membership; blocks the chunk rule of this doc and of the cooker).
- Module decisions, 2026-12-27 (no ADR): the Manifest's shape (paths table and one plan per target); the web target order S3TC, ASTC, ETC2; one chunk per resource per target; manifest file forms (JSON in the shell HTML, CBOR in the archive); bundles returns bytes by ResourceId, and paths belong to resource_loader.
