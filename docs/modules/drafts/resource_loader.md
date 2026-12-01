# Module Draft: resource_loader

Exploratory pre-contract draft (precedes `docs/modules/resource_loader.md`).

- **Identity & placement**
  - **Proposed name**: `resource_loader` (alternatives: `assets`, `asset_manager`, `asset_loader`)
  - **Roadmap phase(s)**: `P2`, `P4`, `P12`
  - **Scope**: Asynchronous runtime asset loading via `vfs`, dependency graph resolution, `AssetId`-to-resource caching with handle-based lifetimes, desktop hot-reload notifications, and asset load-order logging (feeding Phase 12 archive splitting).
  - **Non-goals / boundaries**:
    - NOT `common` (does not define `AssetId`, `Handle<Tag>`, or base asset reference types; uses them)
    - NOT `vfs` (does not implement filesystem schemes or HTTP/IndexedDB reads)
    - NOT `resource_formats` (does not define binary decoding layouts; invokes `resource_formats` decoders)
    - NOT `cooker` (does not import glTF or cook raw assets offline)
  - **Likely dependencies**: `common`, `clock`, `logging`, `eventloop`, `vfs`, `resource_formats`, `serialization` (for asset manifest/meta), optional `telemetry` (or load-log hook)
  - **Likely consumers**: `scene_loader`, `renderer`, `rigging`, `physics`, `audio`, `ui_rml`, `editor_state`, `loading_screen`, `game_framework`

## 1. Typical features (baseline in popular game engines)
- **Async asset registry & deduplicated cache (`AssetId` -> `Handle<T>`)**
  - Concurrent requests for the same `AssetId` coalesce onto a single in-flight load; cached assets stay alive while referenced and release deterministically when unreferenced / garbage-collected
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 4)
    - **Web / headless note**: Tested headlessly using `MemoryVfs` + `eventloop::FakeLoop` with mocked/fixture binary payloads.
- **Transitive dependency resolution**
  - Loading a material automatically requests its referenced textures and shaders; loading a scene/prefab preloads or awaits referenced meshes/clips/audio
    - **Game 1 relevance**: `required`
    - **Web / headless note**: Cycle detection in dependency manifest prevents deadlocked `Task` awaits; uses `eventloop::all` for parallel sub-asset fetching!
- **Type-specific loader plugins (`AssetCodec` / factory hooks)**
  - Pluggable typed loaders so `renderer` registers GPU mesh/texture/shader uploaders, `audio` registers sound clip loaders, `physics` registers hull loaders, without `resource_loader` depending downward on `renderer`/`audio`/`physics`!
    - **Game 1 relevance**: `required` (critical to avoid circular dependencies)
    - **Web / headless note**: Headless tests register lightweight fake asset objects (no GPU/audio device needed).
- **Desktop hot-reload propagation**
  - Reloading modified assets in place on desktop dev builds and notifying dependent subscribers (`renderer` materials, `scene_loader`, `ui_rml`)
    - **Game 1 relevance**: `required` for Phase 3/10 dev workflow
    - **Web / headless note**: Compiled out or inert on `wasm32` release builds.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Automatic time-sliced upload & decode budgeting per frame**
  - **What it is**: Instead of decoding 20 cooked meshes and uploading 15 textures inside a single frame turn (causing a 100 ms mobile hitch), spreads post-fetch decoding/GPU upload across turns within a millisecond budget using `clock::monotonic_now()`.
  - **Where seen**: Unreal Async Loading Thread + `EDL`, Unity `AsyncReadManager` + `TimeSliced` upload plugins.
  - **Value vs cost for archforge**: Very valuable on single-threaded `wasm32` (Snapdragon 662) during level transitions or background streaming while keeping 60 fps animations on the loading screen!
  - **Status**: `prototype spike`
- **Asset memory-pressure eviction & soft-reference prefetching**
  - **What it is**: Maintaining an LRU cache of recently unloaded assets up to a byte budget (e.g., 64 MB on mobile browser), evicting least-recently-used textures/meshes immediately when memory spikes.
  - **Where seen**: Console/mobile streaming managers and Unreal Texture/Mesh Streaming Pools.
  - **Value vs cost for archforge**: Useful if Game 1 has multiple distinct levels in one session on low-RAM mobile browsers; easy to bolt on if `resource_loader` tracks refcounts + byte weights.
  - **Status**: `defer (keep seam)`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Built-in Phase-12 load-order causality & dependency recorder**
  - **Concept**: From day one, records an ordered timeline per level/phase: `(timestamp_from_boot, scene_or_caller_tag, AssetId, parent_AssetId, byte_size, cache_hit)` and emits a ready-to-use split hint manifest for `cooker`/`bundles` (`intro`, `level1`, `shared`).
  - **Why meaningful in this module**: `_GLOBAL_ROADMAP.md` and `docs/constraints.md` rely on asset-load logs from day one to partition release archives cleanly—baking causality tracking directly into the loader guarantees zero blind spots.
  - **Prerequisite / seam needed**: `clock::monotonic_now()` + `telemetry` / dev log export hook.
  - **Feasibility**: `cheap experiment`
- **Cancellation-safe coalesced `Task` fan-out (`SharedLoadState`)**
  - **Concept**: Two independent callers (`scene A` and `UI icon B`) both `co_await load<Texture>(id)`; if `scene A` is destroyed (cancelling its `Task`), `UI icon B` still receives the completed asset cleanly, while cancelling *both* callers before completion actually aborts/drops the unnecessary work cleanly with zero leaks (`eventloop` B8).
  - **Why meaningful in this module**: Native C++ coroutines usually break or double-run if two tasks share a naive `Task<T>`; explicit ref-counted in-flight slot solves shared cancellation deterministically on single-threaded WASM.
  - **Prerequisite / seam needed**: `eventloop::Task` + loop-thread slot map.
  - **Feasibility**: `needs spike`
- **Contract-enforced fallback asset guarantees (`FallbackPolicy`)**
  - **Concept**: Separates `AssetLoadError` (returns `expected` for tools/scenes that must abort or report cleanly) from runtime visual resilience (missing optional texture falls back to a tiny procedural checkerboard while logging one deduplicated `check`/error entry per `AssetId`, never spamming 60 logs/sec).
  - **Why meaningful in this module**: Matches `ADR-009` ("never crash, keep scene state intact in editor/browser") while avoiding log flooding on missing mod files.
  - **Prerequisite / seam needed**: `logging` + `common::expected`.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Asset ownership & handle contract (`AssetRef<T>` / `Handle<AssetTag>` vs `std::shared_ptr<const T>`)**
  - **Question**: How do `ecs`, `scene_loader`, `renderer`, `audio`, and gameplay code hold loaded assets, and how are assets freed? (`ADR-003` explicitly defers this decision to the asset module!)
  - **Candidate options**:
    - Option A: Engine-owned `AssetHandle<T>` / `Handle<AssetTag>` (generation-checked slot handle with explicit ref-counted pin/unpin or `std::shared_ptr`-like RAII wrapper `AssetRef<T>` backed by `resource_loader`'s slot table so hot-reload and context-loss can swap the underlying slot in-place).
    - Option B: Raw `std::shared_ptr<const T>` returned directly to callers.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `common`, `ecs` components, `scene_loader`, `renderer`, `rigging`, `physics`, `audio`, `ui_rml`, `game_framework`, `editor_panels`.
    - **Affected artifacts / data**: Reflection/serialization bindings for asset fields inside components.
    - **Behavioral breakage**: Raw `shared_ptr<const T>` prevents hot-reload / GPU context-loss replacement in-place without updating every ECS component holding the pointer, and hides asset eviction/budget visibility!
  - **Containment seam (if any)**: Separate `AssetId` (serializable persistent identity in `common`) from `AssetRef<T>` / `Handle<T>` (runtime loaded pin) with a single uniform `resolve`/`get` API.
  - **Tentative pick**: Option A (slot-table-backed `Handle` / RAII `AssetRef<T>` preserving stable identity across hot-reload and WebGL context restoration).

- **Synchronous-handle-with-placeholder vs async `Task<expected<AssetRef<T>, LoadError>>` API**
  - **Question**: Does requesting an asset return a `Task` that resolves only when the asset (and its dependencies) is ready, or return an immediately usable placeholder handle that swaps later?
  - **Candidate options**:
    - Option A: Primary API is `Task<expected<AssetRef<T>, LoadError>>` (async from day one, per roadmap principle #2), with explicit higher-level batch/scene preloading (`scene_loader`, `loading_screen`).
    - Option B: Immediate `Handle<T> request(AssetId)` returning a `Loading` placeholder everywhere.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `scene_loader`, `renderer`, `rigging`, `physics`, `audio`, `ui_rml`, `game_framework`, `loading_screen`.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Placeholder handles force every downstream consumer (`physics` hull creation, `rigging` skeleton validation, `scene_loader` entity setup) to guard against half-loaded/placeholder states on every tick, whereas `Task` composition guarantees valid loaded invariants upon resumption!
  - **Containment seam (if any)**: Keep `resource_loader` purely `Task`-based; if any subsystem (like LOD streaming later) wants non-blocking fallback swaps, let that specific subsystem manage its own low-res/high-res handles explicitly.
  - **Tentative pick**: Option A (`Task<expected<AssetRef<T>, LoadError>>`, matching `vfs` and `eventloop` coroutines).

- **Dependency inversion for typed asset creation (`AssetLoader` registration vs upward dependencies)**
  - **Question**: How does `resource_loader` construct GPU meshes (`renderer`), audio clips (`audio`), and collision shapes (`physics`) without depending on those higher-level modules?
  - **Candidate options**:
    - Option A: Register typed `AssetLoaderBackend` callbacks per `AssetKind` (`register_loader<MeshAsset>(...)`) at module startup; `resource_loader` handles VFS fetch, dependency ordering, caching, and hot-reload centrally, then calls the registered decoder/uploader on the loop thread.
    - Option B: Hardcode concrete asset types inside `resource_loader`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `CMake` dependency graph, `renderer`, `audio`, `physics`, `rigging`, `ui_rml`, `scene_loader`, plus all headless unit tests.
    - **Affected artifacts / data**: Module packs (hardcoding pulls Diligent, Jolt, SDL_mixer, and RmlUI into `resource_loader`'s dependencies!).
    - **Behavioral breakage**: Upward dependencies create circular links (`renderer` <-> `resource_loader`) and destroy headless testing without a GPU/audio device.
  - **Containment seam (if any)**: Pure registration table keyed by `AssetKind` / `TypeId`.
  - **Tentative pick**: Option A (inverted `AssetLoader` registration table so `resource_loader` remains lightweight and headless-testable).

- **`AssetId` -> virtual URI & dependency catalog mapping format**
  - **Question**: How does `resource_loader` map a 64-bit/128-bit `AssetId` (`common`) to a `res://` path and list of dependency `AssetId`s at runtime?
  - **Candidate options**:
    - Option A: Compact binary/CBOR (JSON in dev) `AssetCatalog` loaded once at boot from `res://asset_catalog.*` mapping `AssetId -> {AssetKind, path, bundle_id, deps[]}`.
    - Option B: Path-based lookup only (deriving IDs solely as hashes of `res://...` strings with dependencies parsed from each asset header).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `common`, `cooker`, `bundles`, `scene_loader`, `editor_panels` (asset browser / rename refactoring).
    - **Affected artifacts / data**: Every scene, prefab, and material asset reference breaks on file rename if `AssetId` is literally a path hash rather than catalog-mapped!
    - **Behavioral breakage**: Without a central dependency list in the catalog, `resource_loader` cannot prefetch transitive dependencies in parallel before downloading/reading the parent asset.
  - **Containment seam (if any)**: `AssetCatalog` lookup interface behind `resource_loader` supporting both stable UUID/random `AssetId`s and dev path aliases.
  - **Tentative pick**: Option A (boot-loaded `AssetCatalog` decoupling logical `AssetId` from physical `res://` paths and enabling parallel dependency prefetch).
