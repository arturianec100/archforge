# Module Draft: bundles

Exploratory pre-contract draft (precedes `docs/modules/bundles.md`).

- **Identity & placement**
  - **Proposed name**: `bundles` (alternatives: `packfile`, `archives`, `pak`)
  - **Roadmap phase(s)**: `P2`, `P12`
  - **Scope**: Packed and split archive format reader, `vfs` archive mount backend, chunk manifest index, and background chunk downloading with progress reporting.
  - **Non-goals / boundaries**:
    - NOT `vfs` (does not own mount-scheme routing, overlay priority stack, or loose native/IndexedDB storage)
    - NOT `cooker` (does not build, pack, or split archives offline; only reads the manifest and archive slices at runtime)
    - NOT `loading_screen` (provides progress numbers and states; does not render UI bars or overlays)
  - **Likely dependencies**: `common`, `logging`, `eventloop`, `vfs`, `serialization` (for manifest parsing or lightweight binary TOC), `jsbridge` (for browser streaming fetch/IndexedDB cache integration if needed)
  - **Likely consumers**: `vfs` (mounted as `res://` backend), `loading_screen`, `resource_loader`, `telemetry`, `cooker` (writes the format)

## 1. Typical features (baseline in popular game engines)
- **Packed archive reader & VFS mount backend**
  - O(1) path/AssetId hash lookup inside a binary `.pak`/`.arfpack` archive, supporting byte-slice reads without extracting files to disk
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 12: packed, split archives)
    - **Web / headless note**: Must operate purely from memory buffers, `vfs` `cache://` cached chunks, or desktop file streams; tested headlessly with an in-memory archive blob.
- **Split-chunk manifest (`intro`, `level1`, `shared`, ...)**
  - Index mapping every packed virtual path / `AssetId` to a named chunk (`bundle_id`), byte offset, size, and content hash
    - **Game 1 relevance**: `required` (`docs/constraints.md`: small start archive, rest downloads in background)
    - **Web / headless note**: Enables initial boot under the 5–20 MB brotli download budget while deferring later levels.
- **Background download queue with progress reporting**
  - Prioritized prefetch queue (`request_chunk`, `cancel_chunk`, overall bytes downloaded / total bytes, state: `NotStarted | Downloading | Cached | Failed`)
    - **Game 1 relevance**: `required` (Phase 12 background download and progress UI)
    - **Web / headless note**: Runs on browser main thread via async `fetch` (no threads) or desktop `run_io`; tested with `eventloop::FakeLoop` + simulated chunk stream.
- **Cache persistence in `cache://` (IndexedDB)**
  - Storing downloaded split chunks locally keyed by content hash so repeat visits on a portal skip re-downloading unchanged chunks
    - **Game 1 relevance**: `nice-to-have` (dramatically improves repeat startup time under portal limits)
    - **Web / headless note**: Must handle IndexedDB quota refusal gracefully by falling back to in-memory chunk retention without failing the game.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **HTTP Range-request micro-streaming inside monolithic packs**
  - **What it is**: Keeping one or few large archive files on CDN and fetching only requested 64 KB–256 KB blocks on demand via HTTP `Range` headers with an LRU block cache.
  - **Where seen**: Unreal IoStore HTTP chunked streaming, bespoke WebAssembly streaming asset servers.
  - **Value vs cost for archforge**: Game portals (CrazyGames, Poki, itch.io) vary in static file hosting and `Range`/CORS header support; explicit split chunk files (`intro.bundle`, `level1.bundle`) are far more portable across portals than `Range` headers.
  - **Status**: `out of scope`
- **Differential binary patching (delta bundles between game updates)**
  - **What it is**: Downloading only bsdiff/zstd-dictionary patches when updating an existing bundle cached in `cache://`.
  - **Where seen**: Mobile gacha patchers and MMO launchers (Unity Addressables + custom delta patcher).
  - **Value vs cost for archforge**: Overkill for a 5–20 MB singleplayer browser game where content-hashed whole chunks already skip unchanged levels.
  - **Status**: `defer (keep seam)`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Implicit demand-promotion on `vfs` cache miss**
  - **Concept**: If gameplay or `resource_loader` requests an asset belonging to a chunk that is still queued at low background priority, `bundles` transparently promotes that chunk to `Urgent` priority and awaits its arrival inside the `vfs::read_bytes` `Task`, rather than returning a 404 or forcing gameplay code to manage chunk barriers manually.
  - **Why meaningful in this module**: Eliminates brittle manual "did level2 finish downloading?" races when streaming assets on flaky mobile connections.
  - **Prerequisite / seam needed**: `vfs` async `Task` backend hook + chunk lookup table loaded in the boot `intro` manifest.
  - **Feasibility**: `cheap experiment`
- **Idle-budget-aware download throttling**
  - **Concept**: Coordinates with `telemetry`/`clock` to pause or throttle non-urgent chunk writes into IndexedDB during heavy frame spikes or shader compilation on mobile (Snapdragon 662), resuming once frame time stabilizes.
  - **Why meaningful in this module**: IndexedDB serialization + decompression on single-threaded `wasm32` can cause micro-stutters during active gameplay if triggered unthrottled.
  - **Prerequisite / seam needed**: `clock` frame duration observation and chunk write batching.
  - **Feasibility**: `needs spike`
- **Asset-log-verified coverage self-check**
  - **Concept**: In dev/test runs, compares runtime asset-load logs against the `intro` bundle manifest and flags any boot-time file that spilled into a later bundle (causing synchronous-feeling boot stalls) as a `check` warning.
  - **Why meaningful in this module**: Automates Phase 12 archive-cut validation in CI before shipping to portals.
  - **Prerequisite / seam needed**: `resource_loader` / `vfs` access log + `bundles` manifest query.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Archive compression & WASM decoder boundary (transport-level brotli vs in-bundle compression)**
  - **Question**: Does the engine bundle format store entries uncompressed (relying on HTTP CDN `Content-Encoding: br` / gzip for transfer) or internally compressed per-entry/per-block (requiring a decompressor inside the WASM binary)?
  - **Candidate options**:
    - Option A: Store already-compact cooked formats (`resource_formats`, CBOR, WebP/KTX2) uncompressed or with tiny LZ4 inside chunks, letting CDN brotli compress the `.bundle` download for free in the browser without shipping heavy `zstd`/`brotli` decoder code in WASM.
    - Option B: Per-entry zstd/brotli compression inside `.bundle` requiring a shipped C/WASM decompressor library.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker` packager, `bundles` reader, `CMake` WASM binary dependencies, `loading_screen` size accounting.
    - **Affected artifacts / data**: Every `.bundle` archive format and `cache://` persisted blob.
    - **Behavioral breakage**: In-bundle zstd costs WASM binary bytes and extra RAM copy during decompression; relying purely on HTTP `br` means `cache://` IndexedDB stores uncompressed bytes (larger disk usage, faster CPU load).
  - **Containment seam (if any)**: Keep a 1-byte `CompressionKind` field (`None = 0, LZ4 = 1`) in each entry header so decompression can be added later without breaking the container framing.
  - **Tentative pick**: Option A (`None` / optional lightweight LZ4 inside bundles, relying on HTTP brotli + already-quantized cooked assets to minimize WASM footprint and Snapdragon 662 CPU cost).

- **Chunk residency & memory vs IndexedDB storage policy on `wasm32`**
  - **Question**: Once a chunk finishes downloading in a browser, does it live in `wasm32` linear heap, in IndexedDB (`cache://`), or both?
  - **Candidate options**:
    - Option A: Stream/write completed chunks to `cache://` (or browser cache) and keep only the lightweight TOC + active requested file slices in WASM heap, except for the small `intro` bundle pinned in memory for instant startup.
    - Option B: Keep all downloaded bundles permanently pinned in WASM linear memory (`std::vector<uint8_t>`).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `bundles`, `vfs`, `resource_loader`, `loading_screen` (memory budget metrics).
    - **Affected artifacts / data**: Chunk granularity guidelines in `cooker` (how large a single chunk can be without spiking mobile browser peak memory during `fetch`).
    - **Behavioral breakage**: Pinning all downloaded bundles in 32-bit WASM memory risks OOM crashes on mobile Safari/Chrome; asynchronous read-from-IndexedDB changes read latency and requires `Task` async reads everywhere.
  - **Containment seam (if any)**: Expose `bundles` solely through `vfs`'s async `Task<expected<...>>` contract so callers never assume synchronous pointer access into a bundle buffer.
  - **Tentative pick**: Option A (async chunk reads via `vfs`, small pinned `intro` option, `cache://` backing with graceful in-memory LRU fallback if IndexedDB is unavailable).

- **Content-addressable vs positional chunk naming & manifest versioning**
  - **Question**: How do deployed portal builds reference split chunks cleanly without stale CDN/browser cache mismatches?
  - **Candidate options**:
    - Option A: Build manifest embeds explicit `chunk_id` + content hash (`level1.<hash8>.bundle`) and format version; all lookups go through the manifest loaded at boot.
    - Option B: Static unhashed filenames (`level1.bundle`) with manual version query parameters.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker` archive emitter, `bundles` downloader, `loading_screen`, portal packaging/deploy scripts.
    - **Affected artifacts / data**: Deployed CDN files, cached entries in user `cache://`.
    - **Behavioral breakage**: Static filenames risk loading stale level data against newer WASM code on portal CDN refreshes, causing silent binary schema mismatches in `resource_formats`.
  - **Containment seam (if any)**: Centralize URL resolution inside the `bundles` manifest parser.
  - **Tentative pick**: Option A (content-hashed chunk filenames resolved via boot manifest).
