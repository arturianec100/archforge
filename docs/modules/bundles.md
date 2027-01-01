# Module: bundles

Contract only. Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Typical features, all needed: a packed archive reader, chunks split by bundle, a background download queue with progress, and persistence of downloaded chunks in `cache://`. Exotic features: none. (confirmed)
- Archive format: ZIP, one entry per payload. Entries are zstd (ZIP method 93), except KTX2 texture entries, which are stored, because KTX2 is already supercompressed. Reader and writer through minizip-ng on web and desktop. (confirmed; KTX2 stored decided 2026-12-31)
- Entries are read one at a time. The whole archive is never read into memory. (confirmed)
- Entry names are ResourceIds in 13 lowercase hex digits, with no extension (ADR-036). These names are internal: game code never sees them. (confirmed 2026-12-27)
- bundles returns bytes by ResourceId. It does not resolve paths: resource_loader turns a path into a ResourceId. (confirmed 2026-12-27)
- Targets: native (desktop release, ADR-035) and web (ADR-042). A build holds the payloads of its targets. Each chunk and each archive belongs to one target (ADR-036). (decided 2026-12-31)
- The target is chosen once at startup by the app and given to bundles as an argument. On web, the texture format is chosen per texture by the transcoder from its chain for the device (ADR-042), not by bundles. (decided 2026-12-31)
- The Manifest is a Resource (ADR-037): tag `bundles.manifest`, version 1. It holds the build id, the table of paths (ResourceId to path) and one plan per target. (confirmed 2026-12-27)
- Web: the manifest is JSON in the shell HTML, read once at start. The HTML carries the plans of every target the build ships, so one HTML serves every device. Its size is part of the start budget and is measured before the first web release. (confirmed 2026-12-27)
- Desktop release: the manifest is a CBOR entry `manifest.res` in the archive, as every release Resource file is CBOR (resource_loader B24). (decided 2026-12-27)
- Desktop release: one archive holds the native payloads and the `manifest.res` entry. (confirmed)
- Desktop: archive reads and decoding run on the io thread. A decoding thread pool comes later. (confirmed)
- Web: chunks are downloaded only through the `remote://` scheme of vfs. bundles makes no network calls itself. (confirmed)
- Web: the CDN serves brotli or gzip. Range requests and CORS are not relied on. (confirmed)
- Web: each downloaded chunk is stored in `cache://` as its ZIP bytes, per build and target. Transcoded texture blocks are stored per ResourceId and format (B29). Q-029 is closed: textures are stored as native blocks and other records stay ZIP (ADR-042).
- Dev builds do not use bundles. resource_loader reads the cooked payloads of the current target from `.cache/` (ADR-036). (confirmed 2026-12-27)
- The chunk membership is decided by the cooker from the scene graph, by the chunk rule in Design rules. bundles reads the plans and does not decide them. (decided 2026-12-31; the rule of ADR-036 was moved here)
- Unseen 1 (a read that misses an unloaded chunk promotes it to urgent and waits) is in the contract. Unseen 2 and 3 are not in v1: Q-030, Q-031. (confirmed)
- When a new build starts, caches of old builds are removed. Caches of the same build for other targets stay. (confirmed; default for the second part)
- Chunks per scene: one chunk per .scn file. For the web target, each has a texture chunk `<name>_tex` with its KTX2 entries. A resource is in the chunk of every scene that reaches it, so duplication across scenes is accepted (Q-042, option A; to be revisited during the first game). (decided 2026-12-31)
- Start and unreferenced: resources listed by the build config, and what they reach, are in `start`. Resources that no scene reaches are in `unreferenced`. (decided 2026-12-31)

## Purpose
The release transport for cooked and Resource payloads: reads entries by ResourceId from one archive on desktop, and from chunks downloaded to `cache://` on web. Holds the Manifest type and the download queue.
It is NOT paths and names (resource_loader), NOT slots and object ownership (resource_loader, ADR-039), NOT the choice of target (the app), NOT chunk membership (cooker, Q-035), NOT payload formats (resource_formats, renderer), NOT the cooker's writing of archives, NOT the Resource file format (resource).

## Public API
- `Manifest` (Resource, tag `bundles.manifest`, version 1). Fields: `build_id` (string); `paths` (map from ResourceId to its `res://` path; read by resource_loader only); `plans` (map from Target to TargetPlan).
- `TargetPlan` (plain aggregate): `start_chunk` (chunk name); `chunks` (sequence of ChunkInfo).
- `ChunkInfo` (plain aggregate): `name` (chunk name); `bytes` (size of the ZIP file, uint64_t); `resources` (sequence of ResourceId held by the chunk).
- `Target` (enum class): Native, Web (ADR-035, ADR-042).
- `open_web(manifest, base_url, target)` and `open_archive(native_path, target)`: return `expected<Bundles, BundlesError>`. `open_web` takes the manifest the resource module parsed from the shell HTML. `open_archive` reads `manifest.res` through the resource module and checks the plan of the target. Each call starts the backend for its platform.
- `Bundles`: `read(ResourceId, chunk name or none)` returns `Task<expected<std::vector<std::byte>, BundlesError>>`: the bytes of one entry (decompressed when zstd), read from the named chunk or from a chunk chosen by B9. `contains(ResourceId)` answers from the plan of the target.
- `ChunkQueue` (web): `request(name, priority)` with priority `Background` or `Urgent`; `cancel(name)`; `state(name)` returns `NotStarted`, `Downloading`, `Cached` or `Failed`; `done_bytes()` and `total_bytes()`.
- `BundlesError` (enum class): `BadManifest`, `UnsupportedTarget`, `NotInPlan`, `DownloadFailed`, `Corrupt`.

## Consumer summary
For resource_loader (the only caller of `read`) and the app at startup.
- `open_web` and `open_archive` are called once at startup, with the target the app chose (B1, B24).
- A manifest that is malformed, or has no plan for its target, is refused as a whole (B2).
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
- B2: A manifest is refused as a whole with BadManifest when: its build id is empty; a chunk name breaks the grammar of Design rules; `start_chunk` of a plan is not among its chunks. A ResourceId may be in several chunks of one plan (decided 2026-12-31). A missing plan for the requested target gives UnsupportedTarget. Nothing is opened and nothing is removed from `cache://` (default).
- B3: A ResourceId that is not in the plan of the target gives NotInPlan (default).
- B4: A chunk is at `remote://b<build_id>/<name>.zip`. The URL has no query string (confirmed).
- B5: A downloaded chunk is stored at `cache://bundles/<build_id>/<target>/<name>.zip`, as the downloaded ZIP bytes, with one `write_file` (ADR-026). The target is part of the key (ADR-036).
- B6: A download whose size differs from `bytes` in the plan fails with `DownloadFailed` and writes nothing (default).
- B7: `request(Urgent)` moves a chunk ahead of queued `Background` chunks. It does not stop a download in progress (default).
- B8: `done_bytes()` sums the sizes of chunks in state `Cached`. `total_bytes()` sums the sizes of all chunks of the target. Progress is not reported inside a chunk (default).
- B9: A `read` names the chunk to read from, or none. With a name: if that chunk is not `Cached`, it is requested as `Urgent` and the read waits for it (confirmed). Without a name: a cached chunk of the plan that holds the id is used; if none is cached, the first chunk of the plan that holds the id is requested as `Urgent` (default). Cancelling the caller's read does not cancel the chunk download, which other reads may wait for.
- B10: `contains` answers from the plan of the target and never downloads (default).
- B11: When a cached chunk is missing (vfs `NotFound`, vfs B11), its state becomes `NotStarted`, and the read that found it missing requests it again as `Urgent` (default).
- B12: A failed download sets state `Failed`. A read waiting for that chunk fails with `DownloadFailed`. There is no automatic retry; a new `request` retries (default).
- B13: Errors are mapped by resource_loader, not by bundles: `NotInPlan` becomes `NotFound`; `DownloadFailed` becomes `Io`; `Corrupt` becomes `Corrupt`.
- B14: On web, at most one chunk's bytes are held in wasm memory at a time. A read from another chunk releases the held bytes first (default).
- B15: A `read` decompresses only the requested entry (confirmed).
- B16: Desktop: the archive is opened once. Its central directory is read at open; each entry is read by seeking (confirmed).
- B17: Desktop: archive calls run on the io thread one at a time (default).
- B18: Entries are zstd (method 93), except KTX2 texture entries, which are stored (method 0). An entry with another method is `Corrupt` (confirmed; the stored KTX2 case decided 2026-12-31).
- B19: A CRC32 mismatch of an entry, or a ZIP structure that cannot be read, is `Corrupt`. On web the chunk is removed from `cache://` and its state becomes `NotStarted`. On desktop the read fails and the archive stays open (default).
- B20: Cache cleanup runs after `open_web` accepts the manifest. It removes every folder under `cache://bundles/` whose name is not the `build_id`, recursively. Folders of the same build for other targets stay (confirmed; ADR-036).
- B21: A cleanup that fails (quota or io) does not stop the start; it is logged at warn level (default).
- B22: removed (bundles has no vfs backend and no write call).
- B23: Dev builds do not call `open_web` or `open_archive`. resource_loader reads `.cache/` (confirmed 2026-12-27).
- B24: The target is an argument of the open functions. bundles never chooses a target and never reads capabilities (default).
- B25: bundles does not use `paths` of the Manifest. Paths are used by resource_loader only (resource_loader B23) (default).
- B26: Which chunks hold a resource is written in the plan by the cooker, by the chunk rule of Design rules. bundles only reads it.
- B27: A desktop archive holds the native payloads and `manifest.res`. A ResourceId missing from the archive gives `NotInPlan` (default).
- B28: A KTX2 entry is returned as stored, without decompression (B18); the transcoder receives those bytes unchanged (default).
- B29: Transcoded texture blocks are stored at `cache://bundles/<build_id>/web/tex/<ResourceId hex13>.<format>`, one `write_file` per texture and format (ADR-026). The format is the one the transcoder chose for the device (ADR-042). texture_transcode writes them through vfs; bundles owns the key. The cleanup of B20 covers them (default).
- B30: When every texture of a `_tex` chunk has its blocks stored (B29), the chunk's file is removed from `cache://` at once. A texture whose blocks are missing later (for example after the browser cleared its storage) makes its chunk download again (default).

## Design rules
- Manifest file forms: web, the shell HTML holds a `<script type="application/json" id="arf-manifest">` element with the JSON of the Manifest. The writer replaces `</` with `<\/`, which is valid JSON. Desktop, the archive holds the CBOR of the Manifest as entry `manifest.res`. Dev, bundles is not used.
- The Manifest's bytes are produced and parsed by the resource module (ADR-037). bundles has no format of its own.
- ResourceIds in the manifest are plain unsigned 64-bit numbers, below 2^52 (ADR-036; serialization B19). The `paths` values are `res://` paths (ADR-025).
- Archive entry names are the 13-digit lowercase hex form of the ResourceId, with no extension (ADR-036). Entry names of a target's payloads are unique within the archive.
- Chunk names: ASCII letters, digits, `_` and `-`. The file is `<name>.zip`; a texture chunk is `<name>_tex.zip`. A name that breaks this grammar is BadManifest (B2).
- Chunk URLs are relative to the `remote://` base, which is the origin of the page. A chunk on another origin is not supported (default).
- `bytes` of a chunk is the size of its ZIP file.
- minizip-ng is built with zstd and without deflate (verify). Entries use only the stored and zstd methods, so no zlib is needed on web (verify).
- The web queue reads through vfs `remote://` and writes through vfs `cache://`. It never calls fetch or IndexedDB directly.
- Desktop archive: the native path is given by the app. Default: `res.zip` next to the executable. The archive is opened through minizip-ng's file stream on that path. This is the only access to a native file outside the vfs native backend (default; desktop release only).
- The size of one decompressed entry is the limit of one `read`.
- Chunk rule (module decision, 2026-12-31): a chunk is named after the base name of its .scn file, with characters outside the chunk grammar replaced by `_`; two scenes with one name are a cook error. A resource is in the chunk of every .scn that reaches it through ResourceRef or nested fields, directly or through nested scenes. A scene file is in its own chunk.
- A resource listed in the build config's start list, or reached from it, is in `start` only. A resource that no scene reaches is in `unreferenced` and loads when first read (B9).
- Meshes, skeletons, clips, hulls and Resource files are in `<name>.zip`. For the web target, KTX2 textures are in `<name>_tex.zip`; for native, textures are in `<name>.zip`.
- The cook report (cooker.md) lists for each chunk the bytes it shares with other chunks, so the grouping can be revisited with data.
- The cooker writes the plans by the chunk rule below. bundles trusts them and still refuses a manifest that breaks B2.
- The manifest in the shell HTML grows with the number of resources, targets and paths. It is part of the start budget (constraints.md); the size is measured before the first web release.

## User messages
None.

## Test strategy
doctest, one file `tests/bundles_test.cpp` (ADR-010). Fakes: vfs `MemoryVfs`, vfs `FaultInjectingVfs`, a fake `remote://` backend that serves bytes from memory, a fake Resource reader that returns fixture manifests, and a test-only ZIP writer (minizip-ng) that builds archives in memory with zstd entries.
- Manifest: a valid manifest opens; an empty build id, a bad chunk name, and a `start_chunk` not in the chunks each give BadManifest (B2); a resource in two chunks of one plan is valid (B2); a target with no plan gives UnsupportedTarget (B2).
- A ResourceId not in the plan gives NotInPlan (B3). `contains` answers from the plan with no downloads (B10).
- Queue states `NotStarted` to `Downloading` to `Cached`; a size mismatch gives `Failed` and writes nothing (B6, B12).
- Cache key contains the build and the target (B5). Cleanup removes other build folders and keeps other targets of the same build (B20); a cleanup failure only logs (B21).
- Urgent read: a read that misses waits, then completes after `FakeLoop` turns; the chunk is requested as `Urgent` (B9); `Urgent` runs ahead of queued `Background` chunks (B7). A cancelled read leaves the chunk download running (B9).
- Progress: `done_bytes()` counts only `Cached` chunks (B8).
- A cache `NotFound` resets the state and requests the chunk again (B11).
- A flipped byte gives `Corrupt` and removes the chunk from cache (B19); a non-zstd entry other than a stored KTX2 entry gives `Corrupt` (B18); a stored KTX2 entry is returned unchanged (B28).
- A read without a chunk name uses a cached chunk that holds the id, and requests the first chunk of the plan that holds it otherwise (B9).
- Texture blocks: the key holds the build, `web` and the format (B29); the `_tex` file is removed when all its textures are stored, and a read after the blocks are lost downloads it again (B30).
- Archive: reading one entry from a multi-file archive leaves the other entries unread; a counting test stream shows only the requested entry was read (B15, B16). A ResourceId missing from the archive gives NotInPlan (B27).
- A second open is a violation: the check fails and the first open stays (B1).
- Checked by hand, not in doctest: a real CDN response (brotli, no Range); IndexedDB quota on the Nokia 5.4; a desktop release with a real archive on Linux; the wasm size of minizip-ng with zstd (Q-028 context); the size of the manifest in the HTML with a realistic resource count and paths.

## Decisions
- Global: ADR-025 (scheme `remote://`), ADR-026 (atomic writes), ADR-027 (versions per type; the manifest's version is its own), ADR-035 (native payloads), ADR-036 (ResourceId names, cache keys, cleanup), ADR-037 (the Manifest is a Resource), ADR-039 (slots and holders are in resource_loader), ADR-040 (threads: none in bundles except the desktop io thread), ADR-042 (web textures: KTX2 entries and cached blocks).
- Open: Q-030 and Q-031 (not in v1); Q-042 (chunk duplication across scenes, revisited during the first game). Q-028 and Q-029 are closed by ADR-042.
- Module decisions, 2026-12-27 (no ADR): the Manifest's shape (paths table and one plan per target); the web target order S3TC, ASTC, ETC2; one chunk per resource per target; manifest file forms (JSON in the shell HTML, CBOR in the archive); bundles returns bytes by ResourceId, and paths belong to resource_loader.
- Module decisions, 2026-12-31 (no ADR): targets are native and web; the chunk rule with `start` and `unreferenced` (Design rules); a resource may be in several chunks (B2); read names its chunk or takes a cached one (B9); KTX2 entries are stored (B18); the block key and the removal of `_tex` (B29, B30).
