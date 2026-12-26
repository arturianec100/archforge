# Module: vfs

Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Four schemes: `res://` (game data), `user://` (saves and settings), `cache://` (disposable data; the engine may remove it at any time), `remote://` (read-only, web builds only: files at a base URL of the page origin, used by bundles). ADR-025 amended 2026-12-26. (confirmed)
- Path grammar differs: `res://` and `remote://` use ASCII; `user://` and `cache://` use UTF-8 in NFC (ADR-025). (confirmed)
- Normalization and character classes use utf8proc; its license and size are verified before the first implementation. (chosen in chat)
- `res://` is read-only in the game and read-write in the editor. The editor writes sources the way Godot tool scripts write `res://`. (confirmed)
- Operations are named `read_file` and `write_file`. (confirmed)
- Writes replace a whole file atomically (ADR-026). Streaming writes come later as a new call, without changing callers. (confirmed)
- No range read in v1. `read_range` is removed. A module that needs part of a file (bundles, for an archive) does its own seeking inside its own backend. (confirmed)
- Each scheme has one backend in the first game. Overlay mounts with priorities come after the first game. (confirmed)
- The backend is a public interface: the app and modules (bundles) mount backends for schemes. vfs implements the native folder, fetch (`remote://`), IndexedDB and memory backends. The fetch function is not in the public API: the file's origin is hidden behind its scheme. (default; needed for bundles)
- Desktop file watcher for shader and asset hot reload: development builds and release builds of the editor only; not in game builds, not on web. (confirmed)
- Provenance observer on `res://` reads, feeding the asset load log for archive splitting, before the first game. (confirmed)
- Storage health (persistent, ephemeral, quota exceeded) and a fault-injecting backend, before the first game. (confirmed)
- The fault-injecting backend is deterministic in tests. In debug game builds a setting enables it with random behavior and a logged seed. Not in release builds. (confirmed)
- Browsers: IndexedDB 2.0, no fallback store. Android Chrome, iOS Safari, desktop Chrome and Firefox must work. (confirmed)
- Async results are `eventloop::Task<expected<T, VfsError>>`. (confirmed)
- Any thread may queue a request and poll its result. Only the loop thread may await. (confirmed)
- `remove` of a directory is recursive when asked. The confirmation dialog is the GUI's job; vfs asks nothing. (confirmed)

## Purpose
Asynchronous access to virtual paths in four schemes: read, write, stat, list, directory create and remove. Mounts backends for schemes.
It is NOT archive or chunk content (bundles), NOT typed asset caching (resource_loader), NOT the loop or its io thread (eventloop).

## Public API
- `VirtualPath`: validated value type. Parsing returns `expected<VirtualPath, VfsError>`. It holds the scheme and the segments. Its text form is the canonical path (NFC for `user://` and `cache://`).
- Loop thread only, each returning a Task of `expected<T, VfsError>`: `read_file(path)`, `write_file(path, bytes)`, `exists(path)`, `stat(path)` (size and whether it is a directory), `list(path)` (names of direct children), `create_dir(path)`, `remove(path, recursive = false)`.
- Any thread: `read_request(path)` and `write_request(path, bytes)` return `Request<T>` with `ready()` and `take()`. Both are thread-safe. The work is the same as above; the result is stored for polling.
- `mount(scheme, Backend)`: called by the app at startup. A scheme with no mounted backend gives `NotFound` (B24).
- `Backend`: public abstract interface. `read_file`, `exists`, `stat` and `list` are required. `write_file`, `create_dir` and `remove` have defaults that return `ReadOnly`. Implementations are defined in B25.
- `make_remote_backend(base_url)`: the `remote://` backend for web builds. The base URL is relative to the origin of the page.
- `VfsError`: enum class with `NotFound`, `InvalidPath`, `ReadOnly`, `Io`, `QuotaExceeded`, `NotEmpty`.
- `on_open(observer)`: `observer(path, mount, size)` for each successful read of a `res://` file.
- `storage_health()`: `Persistent`, `Ephemeral` or `QuotaExceeded`.
- `FaultInjectingVfs`: decorator over any backend. Adds delay, aborts a read midway, or fails a write with a chosen error, selected by path pattern.
- `watch(path, fn)`: development desktop builds and release builds of the editor. Changes arrive as events through `eventloop` `post`.

## Consumer summary
For agents of other modules that read or write files through vfs.
- Paths are `res://`, `user://`, `cache://` or `remote://` followed by `/`-separated segments. Build them with `VirtualPath` and check the result (B1-B4).
- Case matters. Names are compared exactly, never folded (B5).
- `res://` is read-only in the game, and `remote://` is always read-only. A write to a read-only scheme returns `ReadOnly` (B7).
- `write_file` is all-or-nothing: a reader sees the old or the new content (B8).
- `cache://` content may vanish at any time; handle `NotFound` (B11).
- Operations return a Task. Dropping an unfinished Task abandons the operation (B15).
- `remove` of a non-empty directory needs `recursive = true`, otherwise `NotEmpty` (B13).
- Files are read whole. There is no range read (B10 and B23 removed).
- From any thread, use `read_request` or `write_request` and poll `ready()` and `take()`. Await only on the loop thread (B14).
- Errors are `VfsError` values. Compare with the enum; new values are only added at the end (B19).
- A scheme with no mounted backend gives `NotFound` (B24).

## Threading model
- Loop thread: every Task operation, awaiting them, `mount`, the `on_open` and `watch` callbacks.
- Any thread: `read_request`, `write_request`, `ready()`, `take()`.
- Desktop: the work of a backend runs on the eventloop io thread; the result is posted to the loop thread and stored. Web: the work uses browser APIs and completes on the loop thread.
- vfs creates no thread; the io thread is owned by eventloop (constraints.md).

## Behavior rules
- B1: A path is `scheme://` followed by segments separated by `/`. The schemes are `res`, `user`, `cache` and `remote`. Any other scheme gives `InvalidPath`.
- B2: A segment is not empty and is not `.` or `..`. A segment has no `\`, no NUL and no control characters. A violation gives `InvalidPath`.
- B3: A `res://` or `remote://` segment has only ASCII letters, digits, `_`, `-` and `.`.
- B4: A `user://` or `cache://` segment has only letters, marks, decimal digits, `_`, `-`, `.` and space, stored and compared in NFC. Emoji and other symbols give `InvalidPath`.
- B5: Paths are case-sensitive. No case folding anywhere.
- B6: A path from data (a file, scene JSON) that breaks B1-B4 returns `InvalidPath`. A path written in code that breaks them fails `check` (ADR-009).
- B7: A write to a read-only scheme returns `ReadOnly`. `res://` is read-only in the game; `remote://` is always read-only. The editor mounts a writable backend for `res://`.
- B8: `write_file` replaces the whole file. A reader sees the old or the new content, never a mix. If the write fails, the old content stays (ADR-026).
- B9: Reading a missing file returns `NotFound`. Reading a directory as a file returns `Io` (default).
- B10: removed (`read_range` removed 2026-12-26).
- B11: The engine may remove `cache://` content at any time, when quota is short. A removed file gives `NotFound`.
- B12: `create_dir` creates missing parent directories (default).
- B13: `remove` of a file removes it. `remove` of a directory with `recursive = false` removes it only if it is empty; otherwise it returns `NotEmpty`. With `recursive = true` it removes the whole tree. vfs asks no confirmation.
- B14: Task operations are called and awaited on the loop thread only. `read_request` and `write_request` may be called from any thread; their `ready()` and `take()` are thread-safe, and `take()` moves the result out once. Results are delivered on the loop thread.
- B15: Dropping an unfinished Task abandons a read. A write that already reached the backend finishes or rolls back under B8, and its result is discarded (default). This follows eventloop B8.
- B16: `on_open` is called once for each successful read of a `res://` file, before the read result is delivered (default).
- B17: `watch` is compiled into development desktop builds and release builds of the editor. It is not compiled into game builds, and not on web. (confirmed)
- B18: `storage_health()` returns `Persistent` when data is kept across sessions, `Ephemeral` in a session that discards data at tab close, and `QuotaExceeded` after a write failed for quota. The detection method per browser is to be verified (verify).
- B19: `VfsError` values are `NotFound`, `InvalidPath`, `ReadOnly`, `Io`, `QuotaExceeded`, `NotEmpty`. New values are added at the end only.
- B20: `FaultInjectingVfs` is never in release builds. In tests it is deterministic. In debug game builds a setting enables it with random behavior and a logged seed. A rule that matches no path has no effect.
- B21: In the first game each scheme has one backend. `res://` is the native folder backend in dev builds and the bundles backend in release builds (web and desktop). `user://` and `cache://` are the native backend on desktop and the IndexedDB backend on web. `remote://` is the fetch backend on web. Overlay mounts come later.
- B22: Desktop: backend operations run on the eventloop io thread. Web: backend operations use the browser fetch and IndexedDB APIs.
- B23: removed (`read_range` removed 2026-12-26).
- B24: A path whose scheme has no mounted backend gives `NotFound`. `remote://` is mounted only in web builds (ADR-025).
- B25: A `Backend` completes its Tasks on the loop thread. A backend that does work on another thread (desktop io) posts its completion back to the loop thread (default).
- B26: The `remote://` backend maps an HTTP 404 response to `NotFound`, and any other failed response to `Io`. It sends no range header, no query string and no credentials beyond the browser default (default).

## Design rules
- Web: IndexedDB version 2.0 only. No fallback store.
- Web: one `write_file` is one IndexedDB transaction.
- Desktop: `write_file` writes a temporary file in the same directory, then renames it over the target.
- `Backend` is the public interface of a mounted scheme (B25). vfs implements the native folder, fetch, IndexedDB and memory backends. bundles implements the archive and chunk backends for `res://`.
- The `remote://` backend reads whole files from the base URL. It relies on same-origin serving and does not rely on CORS, Range or compression headers.
- NFC normalization and character classes use utf8proc (chosen in chat). Its license and size are verified before the first implementation.
- Engine code holds no editor logic. The editor mounts a writable `res://` backend itself.
- A backend call never blocks the loop thread.

## User messages
None.

## Test strategy
Pure unit tests with `MemoryVfs`, `FaultInjectingVfs` and a fake `Backend`, in `tests/vfs_test.cpp`, doctest (ADR-010). Injected latency and errors; no real file or browser.
- Path table: one case for each rule B1-B4 with ASCII, Cyrillic, an emoji, `..`, `\`, NUL, a control character, and each of the four schemes.
- NFC: a decomposed and a composed form of one name give the same path (B4). Case: two names that differ only in case are two files (B5).
- Atomic write: a write that fails midway leaves the old content (B8).
- Cancellation: dropping a Task during a read and during a write (B15).
- `ReadOnly` for `res://` in game mode and for every write to `remote://` (B7).
- A scheme with no backend gives `NotFound` (B24).
- `on_open` called once per read (B16).
- `remove` of a non-empty directory without and with `recursive` (B13).
- `read_request` polled from a second fake thread; the result is taken once (B14).
- A fake `Backend` receives the calls and its errors are returned unchanged (B25).
- The `remote://` backend maps 404 to `NotFound` and other failures to `Io` (B26), with a fake HTTP responder.
- Checked by hand on the reference device and on desktop Chrome, Firefox, Android Chrome and iOS Safari: IndexedDB writes, quota behavior, `storage_health` (B18), a real CDN response for `remote://`.

## Decisions
- Global: ADR-025 (paths and schemes, amended 2026-12-26 with `remote://`), ADR-026 (read and write rules).
- Module rules, not ADRs: the public `Backend` interface and the utf8proc use (Design rules); the async shape follows eventloop (B1, B8).
