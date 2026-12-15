# Module: vfs

Max 150 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Three schemes: `res://` (game data), `user://` (saves and settings), `cache://` (disposable data; the engine may remove it at any time): confirmed.
- Path grammar differs per scheme: ASCII in `res://`, UTF-8 in NFC in `user://` and `cache://` (ADR-025): confirmed.
- Path normalization and character classes use utf8proc (Q-020, option A; license and size to verify): confirmed.
- `res://` is read-only in the game and read-write in the editor. The editor writes sources the way Godot tool scripts write `res://`: confirmed.
- Operations are named `read_file` and `write_file`, not `read_bytes` and `write_bytes`: confirmed.
- Writes replace a whole file atomically (ADR-026). Streaming writes come later as a new call, without changing callers: confirmed.
- Typical features needed for the first game: schemes, async file, directory and stat calls, in-memory fake. Overlay mounts with priorities come after the first game: confirmed.
- `read_range` is in the API before the first game. Where a server gives no HTTP Range support, the same call reads the whole file and slices it: confirmed.
- `remove` of a directory is recursive when asked. The confirmation dialog is the GUI's job; vfs asks nothing: confirmed.
- Desktop file watcher for shader and asset hot reload: works in development builds and in release builds of the editor. Not compiled into game builds, not on web: confirmed.
- Provenance observer on `res://` reads, feeding the asset load log for archive splitting: confirmed, before the first game.
- Storage health (persistent, ephemeral, quota exceeded) and a fault-injecting backend: confirmed, before the first game.
- Fault-injecting backend: deterministic in tests; in debug game builds it is switched on by a setting and behaves randomly, with the seed written to the log. Not in release builds. Chrome DevTools cannot inject IndexedDB errors or a read aborted midway, so the backend stays: confirmed.
- Browsers: IndexedDB 2.0, no fallback store. Android Chrome, iOS Safari, desktop Chrome and Firefox must work: confirmed.
- Async results are `eventloop::Task<expected<T, VfsError>>` (K1, option A): confirmed.
- Any thread may queue a request and poll its result. Only the loop thread may await (Q-019, option A): confirmed.

## Purpose
Asynchronous access to virtual paths: read, write, range read, stat, list, directory create and remove, for the three schemes.
It is NOT bundle parsing (`bundles`), NOT typed asset caching (`resource_loader`), NOT the loop or its io thread (`eventloop`).

## Public API
- `VirtualPath`: validated value type. Parsing returns `expected<VirtualPath, VfsError>`. It holds the scheme and the segments. Its text form is the canonical path (NFC for `user://` and `cache://`).
- Loop thread only; each returns a Task of `expected<T, VfsError>`: `read_file(path)`, `read_range(path, offset, size)`, `write_file(path, bytes)`, `exists`, `stat` (size and whether it is a directory), `list` (direct children names), `create_dir`, `remove(path, recursive = false)`.
- Any thread: `read_request(path)` and `write_request(path, bytes)` return `Request<T>` with `ready()` and `take()`. Both are thread-safe. The work is the same as above; the result is stored for polling.
- `VfsError`: `enum class` with `NotFound`, `InvalidPath`, `ReadOnly`, `Io`, `QuotaExceeded`, `NotEmpty`.
- Mount setup: the app calls `mount(scheme, backend)` at startup. The `res://` mode (read-only or read-write) is a field of the config the app passes in. vfs holds no editor code.
- `on_open(observer)`: `observer(path, mount, size)` for each successful read of a `res://` file.
- `storage_health()`: `Persistent`, `Ephemeral`, `QuotaExceeded`.
- `FaultInjectingVfs`: decorator over any backend. Adds delay, aborts a read midway, fails a write with a chosen error, by path pattern. Deterministic in tests; random with a logged seed in debug game builds.
- `watch(path, fn)`: development desktop builds and release editor builds only. Changes arrive as events through `eventloop` `post`.

## Consumer summary
For agents of other modules that read or write files through vfs.
- Paths are `res://`, `user://` or `cache://` followed by `/`-separated segments. Build them with `VirtualPath` and check the result (B1-B4).
- Case matters. Names are compared exactly, never folded (B5).
- `res://` is read-only in the game; a write there returns `ReadOnly` (B7).
- `write_file` is all-or-nothing: a reader sees the old or the new content (B8).
- `cache://` content may vanish at any time; handle `NotFound` (B11).
- Operations return a Task. Dropping an unfinished Task abandons the operation (B15).
- `remove` of a non-empty directory needs `recursive = true`, otherwise `NotEmpty` (B13).
- `read_range` returns the same bytes on every platform (B10).
- From any thread, use `read_request` or `write_request` and poll `ready()` and `take()`. Await only on the loop thread (B14).
- Errors are `VfsError` values. Compare with the enum; new values are only added at the end (B19).

## Threading model
- Loop thread: every Task operation, awaiting them, mount changes, `on_open` and `watch` callbacks.
- Any thread: `read_request`, `write_request`, `ready()`, `take()`.
- Desktop: the work runs on the eventloop io thread; the result is posted to the loop thread and stored. Web: the work uses browser APIs and completes on the loop thread.
- No thread is created by vfs; the io thread is owned by eventloop (constraints.md).

## Behavior rules
- B1: A path is `scheme://` followed by segments separated by `/`. The schemes are `res`, `user`, `cache`. Any other scheme gives `InvalidPath`.
- B2: A segment is not empty and is not `.` or `..`. A segment has no `\`, no NUL and no control characters. Violation gives `InvalidPath`.
- B3: A `res://` segment has only ASCII letters, digits, `_`, `-` and `.`.
- B4: A `user://` or `cache://` segment has only letters, marks, decimal digits, `_`, `-`, `.` and space, stored and compared in NFC. Emoji and other symbols give `InvalidPath`. Classes and NFC use utf8proc (Design rules).
- B5: Paths are case-sensitive. No case folding anywhere.
- B6: A path from data (a file, scene JSON) that breaks B1-B4 returns `InvalidPath`. A path written in code that breaks them fails `check` (ADR-009).
- B7: A write to `res://` returns `ReadOnly` in game mode. In editor mode it is allowed.
- B8: `write_file` replaces the whole file. A reader sees the old or the new content, never a mix. If the write fails, the old content stays (ADR-026).
- B9: Reading a missing file returns `NotFound`. Reading a directory as a file returns `Io` (default).
- B10: `read_range(path, offset, size)` returns the bytes from `offset` up to `offset + size`, cut at the end of the file. The result is the same on every backend.
- B11: The engine may remove `cache://` content at any time, when quota is short. A removed file gives `NotFound`.
- B12: `create_dir` creates missing parent directories (default).
- B13: `remove` of a file removes it. `remove` of a directory with `recursive = false` removes it only if it is empty; otherwise it returns `NotEmpty`. With `recursive = true` it removes the whole tree. vfs asks no confirmation; the GUI does (changed).
- B14: Task operations are called and awaited on the loop thread only. `read_request` and `write_request` may be called from any thread; their `ready()` and `take()` are thread-safe, and `take()` moves the result out once. Results are delivered on the loop thread (changed, Q-019 option A).
- B15: Dropping an unfinished Task abandons a read. A write that already reached the backend finishes or rolls back under B8, and its result is discarded (default). This follows eventloop B8.
- B16: `on_open` is called once for each successful read of a `res://` file, before the read result is delivered (default).
- B17: `watch` is compiled into development desktop builds and release builds of the editor. It is not compiled into game builds, and not on web (changed).
- B18: `storage_health()` returns `Persistent` when data is kept across sessions, `Ephemeral` in a session that discards data at tab close, `QuotaExceeded` after a write failed for quota. The detection method is to be verified per browser (verify).
- B19: `VfsError` values are `NotFound`, `InvalidPath`, `ReadOnly`, `Io`, `QuotaExceeded`, `NotEmpty`. New values are added at the end only.
- B20: `FaultInjectingVfs` is never in release builds. In tests it is deterministic. In debug game builds a setting enables it with random behavior and a logged seed. A rule that matches no path has no effect (changed).
- B21: In the first game each scheme has one backend. Overlay mounts with priorities come after the first game.
- B22: Desktop: operations run on the eventloop io thread. Web: operations use the browser fetch and IndexedDB APIs.
- B23: Web: a `read_range` against a server that does not return HTTP 206 reads the whole file and slices it (B10 holds).

## Design rules
- Web: IndexedDB version 2.0 only. No fallback store.
- Web: one `write_file` is one IndexedDB transaction.
- Desktop: `write_file` writes a temporary file in the same directory, then renames it over the target.
- Backends sit behind one internal interface: native filesystem, browser fetch, IndexedDB, memory (tests), and later bundles.
- NFC normalization and general-category checks use utf8proc (Q-020 closed, option A). Its license and wasm size are verified before the first implementation.
- Engine code holds no editor logic. The app fills the `res://` mode field of the config.
- A backend call never blocks the loop thread.

## User messages
None.

## Test strategy
Pure unit tests with `MemoryVfs` and `FaultInjectingVfs`, in tests/vfs_test.cpp, doctest (ADR-010). Fake latency and fake errors are injected; no real file or browser is used.
- Path table: one case for each B1-B4 rule, with ASCII, Cyrillic, an emoji, `..`, `\`, NUL, and a control character.
- NFC: a decomposed and a composed form of one name give the same path (B4).
- Case: two names that differ only in case are different files (B5).
- Atomic write: a write that fails midway leaves the old content (B8).
- Cancellation: dropping a Task during a read and during a write (B15).
- `res://` read-only mode (B7) and editor mode.
- `read_range` clipping at the end of file (B10).
- `on_open` called once per read (B16).
- `remove` of a non-empty directory without and with `recursive` (B13).
- `read_request` polled from a second fake thread, result taken once (B14).
Checked by hand on the reference device and on desktop Chrome, Firefox, Android Chrome and iOS Safari: IndexedDB writes, quota behavior, `storage_health` (B18), and the Range fallback (B23). Not in doctest.

## Decisions
ADR-025 (paths and schemes), ADR-026 (read and write rules). Module rules, not ADRs: Q-019 (B14, Requirements), Q-020 (Design rules, B4). The async shape follows the Task design of eventloop (B1, B8).
