# Module Draft: vfs

Exploratory pre-contract draft (precedes `docs/modules/vfs.md`).

- **Identity & placement**
  - **Proposed name**: `vfs` (alternatives: `fs`, `storage`, `io_vfs`)
  - **Roadmap phase(s)**: `P2`
  - **Scope**: Asynchronous virtual filesystem with mount schemes (`res://`, `user://`, `cache://`), layered mount overlays (modding seam), canonical path resolution, and pluggable backends (native desktop filesystem, browser `fetch`, browser IndexedDB, and an in-memory backend for headless tests).
  - **Non-goals / boundaries**:
    - NOT `bundles` (does not parse packed/split archive formats or manage background download queues; mounts `bundles` as one backend)
    - NOT `resource_loader` (deals strictly with raw bytes and directory/stat queries, not typed asset caching or dependency graphs)
    - NOT `eventloop` (uses `eventloop::run_io` / `Task<T>` rather than owning background threads)
  - **Likely dependencies**: `common`, `logging`, `eventloop`, `jsbridge` (for browser IndexedDB/fetch C++/JS interop if Emscripten C API isn't sufficient)
  - **Likely consumers**: `resource_loader`, `bundles`, `scene_loader`, `savegame`, `config`, `ui_rml`, `audio`, `renderer` (runtime shaders), `telemetry`, `editor_state`

## 1. Typical features (baseline in popular game engines)
- **Scheme-based virtual paths (`res://`, `user://`, `cache://`)**
  - Clean separation between read-only game assets (`res://`), persistent user saves/settings (`user://`), and disposable cached data (`cache://`)
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 2 exit criteria)
    - **Web / headless note**: `res://` uses `fetch` (or mounted `bundles`) on web and local FS on desktop; `user://` and `cache://` use IndexedDB on web and OS app-data dirs on desktop; `MemoryVfs` fakes all schemes in `doctest`.
- **Async byte read/write/exists/list API**
  - Non-blocking `read_bytes`, `write_bytes`, `exists`, `stat`, `remove`, returning `eventloop::Task<expected<..., VfsError>>`
    - **Game 1 relevance**: `required` (`docs/constraints.md`: loading is asynchronous from day one)
    - **Web / headless note**: On desktop, offloaded to `eventloop`'s single IO thread via `run_io`; on `wasm32`, bridges async browser `fetch` / IndexedDB callbacks directly to `Task` continuations without blocking the browser main thread!
- **Priority-ordered overlay mounts**
  - Multiple backends mounted onto the same virtual root (e.g., base pack < patch pack < mod overlay < loose dev directory)
    - **Game 1 relevance**: `nice-to-have` (also critical dev-mode seam & modding seam from §5 of roadmap)
    - **Web / headless note**: Resolution runs purely in memory on mount table before async backend dispatch.
- **In-memory VFS fake for tests**
  - Deterministic virtual file tree seeded in tests with simulated latency, IO errors, or read-only quotas
    - **Game 1 relevance**: `required` (`docs/constraints.md`: in-memory VFS required)
    - **Web / headless note**: Driven by `eventloop::FakeLoop` / `FakeIo` in headless `doctest` suites.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Desktop file-system watcher hooks routed to `eventloop`**
  - **What it is**: OS-level directory change notifications (`inotify` on Linux) mapped back from physical paths to virtual `res://` URIs for asset/shader/config hot-reload.
  - **Where seen**: Unreal `DirectoryWatcher`, Godot editor resource filesystem, custom hot-reload plugins.
  - **Value vs cost for archforge**: Huge productivity boost in Phase 3 (shader hot-reload) and Phase 10 (editor re-cook), isolated solely to desktop dev builds.
  - **Status**: `prototype spike`
- **Virtual streaming reader / ranged reads (`read_range(uri, offset, size)`)**
  - **What it is**: Byte-range reads without materializing an entire multi-megabyte file in RAM (HTTP `Range` requests on web, `pread` on desktop, slice reads inside `bundles`).
  - **Where seen**: AAA streaming middleware (FMOD streaming, Oodle/Bink streaming, Unreal `IAsyncReadFileHandle`).
  - **Value vs cost for archforge**: Saves peak WASM heap when streaming compressed music or split archive chunks on low-RAM phones.
  - **Status**: `defer (keep seam)`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Cross-platform browser storage-quota & OPFS/IndexedDB self-healing probe**
  - **Concept**: Explicit first-class `StorageHealth` status (`persistent`, `ephemeral_incognito`, `quota_exceeded`) plus atomic two-phase write (`write temp -> verify -> swap`) emulated over IndexedDB so browser tab closes mid-save never leave half-written saves, falling back gracefully to in-memory ephemeral storage in Safari/private tabs with a clear `UserMessage` status.
  - **Why meaningful in this module**: Browser portals frequently run in iframes where third-party IndexedDB is blocked or severely quota-limited; most engines silently crash or drop saves with vague errors.
  - **Prerequisite / seam needed**: `jsbridge` IndexedDB wrapper + clear `VfsError` taxonomy.
  - **Feasibility**: `needs spike`
- **Deterministic fault-injection VFS wrapper for CI**
  - **Concept**: A built-in composable decorator backend (`FaultInjectingVfs`) that injects slow network latency, partial/aborted fetches, stale cache hits, or quota failures per URI pattern inside `doctest`.
  - **Why meaningful in this module**: Lets `resource_loader`, `savegame`, and `loading_screen` prove resilience to mid-load cancellation (`Task` destruction!) and dropped mobile connections in headless CI.
  - **Prerequisite / seam needed**: Clean `VfsBackend` interface and `eventloop::FakeLoop`.
  - **Feasibility**: `cheap experiment`
- **Read-access provenance / asset-load ledger hook**
  - **Concept**: Optional lightweight observer callback on every `res://` open recording `(timestamp, virtual_path, resolved_mount, byte_size)` without polluting `vfs` with asset semantics.
  - **Why meaningful in this module**: Feeds Phase 12 archive splitting (`bundles` / `telemetry`) directly with ground-truth load ordering from day one (`_GLOBAL_ROADMAP.md` Phase 2).
  - **Prerequisite / seam needed**: Subscriber/observer hook or `telemetry` sink.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Async contract shape (`Task<expected<...>>` vs callbacks vs `std::future`)**
  - **Question**: What exact async return type and cancellation mechanism does `vfs` expose to all callers?
  - **Candidate options**:
    - Option A: `eventloop::Task<expected<ByteBuffer, VfsError>>` (lazy coroutine, cancellation by destroying suspended `Task` per `eventloop` B8).
    - Option B: Handle + completion callback (`read_async(path, callback)`), requiring manual callback lifetime tracking at every call site.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `resource_loader`, `bundles`, `scene_loader`, `savegame`, `ui_rml`, `audio`, `renderer`, `cooker`, and every async test.
    - **Affected artifacts / data**: None on disk, but full rewrite of async control flow across 9+ modules.
    - **Behavioral breakage**: Cancellation semantics (destroying an in-flight `Task` when a scene unloads) differ fundamentally between coroutines and callback handles.
  - **Containment seam (if any)**: Keep backend interface simple (`BackendRequest` completing onto `eventloop::post`), so only `vfs`'s top-level `Task` adapter sits between callers and backends.
  - **Tentative pick**: Option A (`eventloop::Task<expected<...>>`, aligning with `eventloop` and roadmap principle #2).

- **Path grammar, canonicalization, and sandbox security rules**
  - **Question**: How are `scheme://relative/path` strings formatted, normalized, and validated (case sensitivity, `..` traversal, trailing slashes, extensions)?
  - **Candidate options**:
    - Option A: Strictly lowercase-recommended, case-sensitive UTF-8 POSIX-style forward-slash paths (`res://meshes/hero.bin`), rejecting `\\`, `..` escapes, empty segments, and NUL bytes with `VfsError::InvalidPath` / `check`.
    - Option B: Permissive OS-native path pass-through or case-insensitive folding everywhere.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `resource_loader`, `bundles`, `scene_loader`, `cooker`, `ui_rml`, `savegame`, `editor_panels`.
    - **Affected artifacts / data**: Every scene JSON, cooked bundle index, `AssetId`-to-path manifest, and RmlUI stylesheet `url(...)` relative path!
    - **Behavioral breakage**: Works on desktop Windows/macOS or local files, then silently 404s on Linux/HTTP/case-sensitive bundle tables.
  - **Containment seam (if any)**: Single `VirtualPath` validated value type (or strict canonicalize helper) enforced at the `vfs` entry boundary.
  - **Tentative pick**: Option A (strict case-sensitive POSIX UTF-8 virtual paths with explicit scheme prefix and traversal rejection).

- **Writable vs read-only scheme invariants & atomic write guarantee**
  - **Question**: Which schemes support writes, and are writes guaranteed atomic / crash-safe?
  - **Candidate options**:
    - Option A: `res://` is strictly read-only at runtime (even on desktop, except explicit editor/cooker physical export APIs); `user://` and `cache://` are writable with whole-buffer atomic replace semantics (`write_bytes` replaces complete file or fails without corrupting previous contents).
    - Option B: Arbitrary streaming byte-append `FileHandle` open for read/write across all schemes.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `savegame`, `config`, `telemetry`, `editor_state`, `ui_rml` caching.
    - **Affected artifacts / data**: Corrupted IndexedDB blobs / JSON saves when browsers close tabs mid-write.
    - **Behavioral breakage**: Streamed random-access writes cannot map cleanly onto browser IndexedDB or HTTP `fetch` backends!
  - **Containment seam (if any)**: Whole-buffer async `read_bytes` / `write_bytes` as primary API, plus optional read-only `read_range` seam for large `bundles` / audio streaming.
  - **Tentative pick**: Option A (read-only `res://`, whole-buffer atomic `write_bytes` on `user://` and `cache://`).

- **Thread-safety & completion execution context**
  - **Question**: From which threads may `vfs` functions be called, and on which thread do `Task` completions resume?
  - **Candidate options**:
    - Option A: Public `vfs` API is loop-thread-only (matching `platform`, `clock`, `eventloop` coroutines); internal desktop IO runs on `eventloop`'s IO thread and posts completions back onto the loop thread.
    - Option B: Arbitrary multi-threaded concurrent calls into VFS mount table with mutexes.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: Mount table (`bundles` dynamic mounting), `resource_loader`, `savegame`, `loading_screen`.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Adding mutex locks around mount tables / callbacks in single-threaded WASM adds dead weight and subtle lock-order races if ever opened later.
  - **Containment seam (if any)**: Keep `VfsBackend::read` stateless/thread-safe for desktop `run_io`, while keeping mount mutation and `Task` resumption strictly on the loop thread (`eventloop` B1/B24).
  - **Tentative pick**: Option A (loop-thread public API, loop-thread resumption, pure data passed into `run_io` on desktop).
