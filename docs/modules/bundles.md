# Module: bundles

Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Typical features are all needed: a packed archive reader as the `res://` backend, chunks split by bundle, a background download queue with progress, and persistence of downloaded chunks in `cache://`. Exotic features: none. (confirmed)
- Archive format: ZIP, one entry per file, every entry compressed with zstd (ZIP method 93), no other method. Reader and writer through minizip-ng on web and desktop. (confirmed)
- Entries are read one file at a time. The whole archive is never read into memory. (confirmed)
- Web: several archives, one per bundle (for example intro, levels, shared). Each chunk is stored in `cache://` as downloaded, as a ZIP. Decompressed records in IndexedDB: Q-029. (confirmed)
- Web: chunks are downloaded only through the `remote://` scheme of vfs. bundles makes no network calls itself. (confirmed)
- Web: the CDN serves brotli or gzip. Range requests and CORS are not relied on. (confirmed)
- Web: the manifest is JSON text in the shell HTML, read once at start through jsbridge. (confirmed)
- Desktop release: one ZIP holds all of `res://`. The manifest is a JSON entry inside it (default, see Design rules). (one ZIP confirmed; manifest location default)
- Desktop: archive reads and decoding run on the io thread. A decoding thread pool comes later. (confirmed)
- Dev builds read `res://` as loose files and do not use bundles. (confirmed for desktop; web debug default)
- Unseen 1 (a read that misses an unloaded chunk promotes it to urgent and waits) is in the contract. Unseen 2 and 3 are not in v1: Q-030, Q-031. (confirmed)
- When a new build starts, caches of old builds are removed. (confirmed)

## Purpose
The content of `res://` in release builds: reads files from one ZIP on desktop, and from chunks downloaded to `cache://` on web. Holds the manifest and the download queue.
It is NOT the schemes and path rules (vfs), NOT typed asset loading (resource_loader), NOT the asset-load log (vfs `on_open`). The cooker writes archives with the rules of this doc.

## Public API
- `Manifest`: the file root (ADR-032: declared and read here). Category `assets`; version: an integer owned by this module. Fields: `build_id` (text), `start_chunk` (name), `chunks` (name and size in bytes of each chunk), `files` (map from a path inside `res://` to the name of the chunk that holds it).
- `read_manifest(text)` and `write_manifest(manifest)`: JSON text. The cooker writes with `write_manifest`; the reader reads with `read_manifest`.
- `open_web(manifest_text, base_url)`: web release. Creates the chunk backend, mounts `res://` with it, starts the cache cleanup and requests the start chunk.
- `open_archive(native_path)`: desktop release. Opens the ZIP, reads the manifest entry, mounts the archive backend for `res://`.
- `ChunkQueue` (web): `request(name, priority)` with priority `Background` or `Urgent`; `cancel(name)`; `state(name)` returns `NotStarted`, `Downloading`, `Cached` or `Failed`; `done_bytes()` and `total_bytes()`.
- `BundlesError`: enum class with `BadManifest`, `NotInManifest`, `DownloadFailed`, `Corrupt`.
- `ChunkBackend` (web) and `ArchiveBackend` (desktop): implement the public `Backend` interface of vfs. Both are used by vfs on the loop thread.

## Consumer summary
- Game code reads `res://` through vfs only. It does not call bundles, except the app at startup.
- `open_web` and `open_archive` are called once at startup, before any `res://` read. A second call is a violation (B1).
- A `res://` read whose chunk is not cached waits for that chunk (B9). A failed download makes the read fail with vfs `Io` (B13).
- `list` and `stat` of `res://` answer from the manifest and never wait for downloads (B10).
- Use `request(Background)` to prefetch and `request(Urgent)` for what is needed next (B7). The queue runs on the loop thread.
- Progress is counted per finished chunk, not per byte (B8).
- A path not in the manifest gives vfs `NotFound` (B3). `NotInManifest` becomes `NotFound`; `DownloadFailed` and `Corrupt` become `Io` (B13).
- Chunk names and the manifest format are not visible to game code.

## Threading model
- Loop thread: the open functions, the queue, progress, the backends' calls from vfs and the Tasks they produce.
- Web: downloads and cache writes complete on the loop thread (vfs fetch and IndexedDB).
- Desktop: archive calls run on the eventloop io thread, one at a time; results return to the loop thread (B17).
- bundles creates no thread of its own.

## Behavior rules
- B1: `open_web` and `open_archive` are called once per process. A second call is a violation: the check logs and yields false, and the first mount stays.
- B2: A manifest whose file root fails the serialization checks (category or version, serialization B8), or whose `build_id` is empty, or whose `files` names a chunk missing from `chunks`, gives `BadManifest`. Nothing is mounted and nothing is removed from `cache://` (default).
- B3: A `res://` path not listed in `files` gives `NotFound`. The archive holds exactly the paths of `files` (default).
- B4: A chunk is at `b<build_id>/<name>.zip` under the `remote://` base. The URL has no query string. (confirmed)
- B5: A downloaded chunk is stored at `cache://bundles/<build_id>/<name>.zip`, as the downloaded ZIP bytes, with one `write_file` (ADR-026). (confirmed)
- B6: A download whose size differs from `bytes` in the manifest fails with `DownloadFailed` and writes nothing (default).
- B7: `request(Urgent)` moves a chunk ahead of queued `Background` chunks. It does not stop a download in progress (default).
- B8: `done_bytes()` sums the sizes of chunks in state `Cached`. `total_bytes()` sums the sizes of all chunks. Progress is not reported inside a chunk (default).
- B9: A `res://` read of a path whose chunk is not `Cached` requests that chunk as `Urgent` and waits for it. (confirmed)
- B10: `list` and `stat` of `res://` answer from `files`. They never download. (default)
- B11: When a cached chunk is missing (vfs `NotFound`, vfs B11), its state becomes `NotStarted`, and the read that found it missing requests it again as `Urgent` (default).
- B12: A failed download sets state `Failed`. A read waiting for that chunk fails with vfs `Io`. There is no automatic retry; a new `request` retries (default).
- B13: The mapping of errors to vfs: `NotInManifest` to `NotFound`; `DownloadFailed` and `Corrupt` to `Io` (default).
- B14: On web, at most one chunk's bytes are held in wasm memory at a time. A read from another chunk releases the held bytes first (default).
- B15: A `res://` read decompresses only the requested entry. (confirmed)
- B16: Desktop: the archive is opened once. Its central directory is read at open; each entry is read by seeking. (confirmed)
- B17: Desktop: archive calls run on the io thread one at a time (default).
- B18: Every entry is zstd (method 93). An entry with another method is `Corrupt`. (confirmed)
- B19: A CRC32 mismatch of an entry, or a ZIP structure that cannot be read, is `Corrupt`. On web the chunk is removed from `cache://` and its state becomes `NotStarted`. On desktop the read fails and the archive stays open (default).
- B20: Cache cleanup runs after `open_web` accepts the manifest. It removes every folder under `cache://bundles/` whose name is not the `build_id`, recursively. (confirmed)
- B21: A cleanup that fails (quota or io) does not stop the start; it is logged at warn level (default).
- B22: The `res://` backends of bundles are read-only: a write returns vfs `ReadOnly` (vfs B7) (default).
- B23: Dev builds do not call `open_web` or `open_archive`. The app mounts `res://` as loose files there (desktop confirmed; web debug default).

## Design rules
- Archive: ZIP, written by the cooker with minizip-ng. Every entry is zstd. An entry name is the path inside `res://` with `/` separators, using the segment grammar of vfs B3.
- Manifest: JSON in every case: web (shell HTML), desktop (entry `manifest.json` in the archive), and dev. The file root is `category: assets` with the module's version (ADR-027).
- Web shell HTML: the manifest is in an element `<script type="application/json" id="arf-manifest">`. The writer replaces `</` with `<\/`, which is valid JSON.
- Desktop: the archive's native path is given by the app. Default: `res.zip` next to the executable. The archive is opened through minizip-ng's file stream on that path. This is the only access to a native file outside the vfs native backend (default; desktop release only).
- Build id: text written by the cooker, unique per build. Default: 32 hex digits of a random 128-bit value.
- Chunk names: ASCII letters, digits, `_` and `-`. The file is `<name>.zip`.
- Chunk URLs are relative to the `remote://` base, which is the origin of the page. A chunk on another origin is not supported (default).
- `bytes` of a chunk in the manifest is the size of its ZIP file.
- minizip-ng is built with zstd and without deflate (verify). If its build needs zlib on web, Q-028 applies.
- The web queue reads through vfs `remote://` and writes through vfs `cache://`. It never calls fetch or IndexedDB directly.
- The size of one decompressed entry is the limit of one `res://` read.
- Decoding happens on the io thread on desktop (confirmed). A thread pool is a later change to this rule.
- The cooker checks that each path is listed once. bundles trusts the check.

## User messages
None.

## Test strategy
doctest, one file `tests/bundles_test.cpp` (ADR-010). Fakes: vfs `MemoryVfs`, vfs `FaultInjectingVfs`, a fake `remote://` backend that serves bytes from memory, and a test-only ZIP writer (minizip-ng) that builds archives in memory with zstd entries.
- Manifest: round trip; a wrong category or version gives `BadManifest` (B2); an empty `build_id` and an unknown chunk in `files` give `BadManifest` (B2).
- Queue states `NotStarted` to `Downloading` to `Cached`; a size mismatch gives `Failed` and writes nothing (B6, B12).
- Urgent read: a read that misses waits, then completes after `FakeLoop` turns; the chunk is requested as `Urgent` (B9); `Urgent` runs ahead of queued `Background` chunks (B7).
- Progress: `done_bytes()` counts only `Cached` chunks (B8).
- `list` and `stat` answer from `files` with no downloads (B10).
- Cache cleanup removes other build folders and keeps its own (B20); a cleanup failure only logs (B21).
- A cache `NotFound` resets the state and requests the chunk again (B11).
- A flipped byte gives `Corrupt` and removes the chunk from cache (B19); a non-zstd entry gives `Corrupt` (B18).
- Archive: reading one entry from a multi-file archive leaves the other entries unread; a counting test stream shows only the requested entry was read (B15, B16).
- Writes return `ReadOnly` (B22). A second open is a violation: the check fails and the first mount stays (B1).
- Checked by hand, not in doctest: a real CDN response (brotli, no Range); IndexedDB quota on the Nokia 5.4; a desktop release with a real archive on Linux; the wasm size of minizip-ng with zstd (Q-028 context).

## Decisions
- Global: ADR-025 (scheme `remote://`, amended 2026-12-26), ADR-026 (atomic writes), ADR-027 (versions of assets, the manifest category), ADR-032 (the manifest is declared here).
- Open: Q-028 (wasm size of sdl_image and zlib; blocks nothing in this contract), Q-029 (decompressed records in IndexedDB; blocks resource_loader.md), Q-030 and Q-031 (not in v1).
