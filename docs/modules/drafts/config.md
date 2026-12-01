# Module Draft: config

Exploratory pre-contract draft (precedes `docs/modules/config.md`).

- **Identity & placement**
  - **Proposed name**: `config` (alternatives: `settings`, `project_config`, `cvars`)
  - **Roadmap phase(s)**: `P1`, `P2`, `P3`
  - **Scope**: Project and runtime configuration tree, typed lookup with defaults, startup/runtime overrides (such as `fixed_step`, `max_frame_dt`, `max_device_pixel_ratio`, vsync, and quality tier), and deterministic validation.
  - **Non-goals / boundaries**:
    - NOT `vfs` (does not implement file/fetch/IndexedDB transport)
    - NOT `savegame` (does not store player progression or per-slot gameplay state)
    - NOT `serialization` (delegates JSON/CBOR parsing mechanics once `serialization` exists)
  - **Likely dependencies**: `common`, `logging`; later optionally `vfs` / `serialization` (or accepts raw config bytes/JSON injected at startup so P1 modules can read config before P2)
  - **Likely consumers**: `eventloop`, `platform`, `renderer`, `audio`, `physics`, `loading_screen`, `editor_state`, `browser_games_portal`

## 1. Typical features (baseline in popular game engines)
- **Hierarchical typed key-value project config**
  - Dotted/sectioned config keys (`eventloop.fixed_step`, `platform.max_device_pixel_ratio`, `renderer.tier`) with strongly typed getters and fallback defaults
    - **Game 1 relevance**: `required` (already referenced by `eventloop` B29/B30 and `platform` B13/B14/B19/B23)
    - **Web / headless note**: Must work synchronously at startup with zero VFS wait (embedded defaults or preloaded config blob); headless tests can construct isolated `Config` instances or install overrides via ADR-007.
- **Layered overrides (defaults -> project file -> platform/tier -> CLI / URL query)**
  - Precedence stack allowing desktop CLI flags (`--renderer.tier=low`) and browser URL parameters / portal overrides in dev builds
    - **Game 1 relevance**: `required`
    - **Web / headless note**: On web, query-string overrides must be allowlisted/sanitized in release builds so players cannot break portal invariants; desktop reads `argc`/`argv`.
- **User preferences / graphics & audio settings persistence**
  - Mutable runtime user settings slice (volume buses, mouse sensitivity, quality preset) separate from read-only project build config
    - **Game 1 relevance**: `required` (Phase 9 settings screen)
    - **Web / headless note**: Persisted asynchronously to `user://` (IndexedDB on web) via `vfs` or host callback; headless tests use an in-memory map.
- **Console variables (CVars) / runtime debug toggles**
  - Named runtime variables inspectable/editable from an in-game debug overlay or editor
    - **Game 1 relevance**: `nice-to-have`
    - **Web / headless note**: Stripped or locked to dev/cheat-flagged keys in release WASM builds to save binary size.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Live hot-reload of project config with transactional rollback**
  - **What it is**: Watching the config file on desktop, validating a full overlay patch atomically, notifying subscribed subsystems, and rolling back if any subsystem rejects the new value.
  - **Where seen**: Custom enterprise live-ops config tools and advanced Unreal Engine CVar/DataAsset hot-reload plugins.
  - **Value vs cost for archforge**: Great iteration speed for tuning `fixed_step`, water parameters, or quality budgets on desktop; low complexity if changes funnel through a single setter API.
  - **Status**: `prototype spike`
- **Remote feature flags & A/B config overlays for web portals**
  - **What it is**: Fetching a tiny signed JSON patch at boot (e.g., disabling WebGPU on a buggy mobile GPU driver family or tuning ad cadence) without re-uploading the WASM bundle.
  - **Where seen**: Mobile live-ops SDKs (Firebase Remote Config, Unity Remote Config).
  - **Value vs cost for archforge**: Very practical once Game 1 ships to browser portals, though must respect the strict 3–10 s startup budget (cannot block boot on slow networks).
  - **Status**: `defer (keep seam)`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Contract-enforced config schema generated from module docs / reflected structs**
  - **Concept**: Every module declares a reflected `Settings` struct (with min/max ranges and `readonly_at_runtime` attributes); `config` rejects out-of-range values with `check` and generates a strict JSON schema for CI and editor validation.
  - **Why meaningful in this module**: Prevents silent typos in config keys (like `max_frame_dt` misspelled) when AI agents generate project configs or tests, and eliminates duplicated validation logic across modules.
  - **Prerequisite / seam needed**: `reflection` (once P2 lands); simple static-registered descriptors in P1.
  - **Feasibility**: `cheap experiment`
- **Hardware-tier auto-calibration profile persisted in `cache://`**
  - **Concept**: On first mobile browser boot, combines GPU renderer string, `devicePixelRatio`, and a brief synthetic warmup benchmark into a deterministic tier preset stored in `cache://` (invalidated automatically when engine/build hash changes).
  - **Why meaningful in this module**: Mobile browsers vary wildly (Snapdragon 662 / Adreno 610 vs desktop WebGPU); manual graphics menus are rare in hypercasual/portal web games, so accurate zero-prompt tier selection keeps FPS playable.
  - **Prerequisite / seam needed**: `rhi`/`renderer` capability probe and `vfs` `cache://` backend.
  - **Feasibility**: `needs spike`
- **Deterministic test-preset diff snapshots**
  - **Concept**: Any test or bug report can dump only the non-default config keys (`diff_from_defaults()`) as a minimal single-line fingerprint logged at startup and attached to `telemetry`.
  - **Why meaningful in this module**: Makes bug reports from diverse mobile browsers and CI matrices immediately reproducible with tiny log footprint (`ARF_STRIP_MESSAGES`-friendly).
  - **Prerequisite / seam needed**: `logging` and `telemetry`.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Key resolution & typing model (flat string CVars vs reflected/typed config structs)**
  - **Question**: Do subsystems query config by string key (`config::get_float("eventloop.max_frame_dt", 0.25f)`) or bind strongly typed reflected config structs per module (`config::read<EventLoopConfig>()`)?
  - **Candidate options**:
    - Option A: String-keyed dotted lookup everywhere in P1, wrapped later by reflected structs.
    - Option B: Module-owned `Config` struct passed to `init(const XConfig&)` or fetched via typed slice, backed by string paths only at parse/override boundaries.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `eventloop`, `platform`, `renderer`, `audio`, `physics`, `loading_screen`, and every unit test passing fake configs.
    - **Affected artifacts / data**: Project config JSON/CBOR structure, CLI override syntax, and `editor_panels` settings UI.
    - **Behavioral breakage**: String lookups scatter magic key strings and fallback defaults across `.cpp` files (making renames silent bugs and duplicating defaults); pure typed structs require updating registration when a module adds a field.
  - **Containment seam (if any)**: Each module defines ONE `ModuleConfig` struct with its defaults in one place; `config` fills/overlays that struct from parsed layers before/at module initialization.
  - **Tentative pick**: Option B (per-module typed config structs populated from layered key-value overrides, keeping `config` independent of `reflection` in P1 via small field tables or manual bind, then upgrading cleanly in P2).

- **Startup initialization timing relative to `vfs` (P1 vs P2 bootstrap order)**
  - **Question**: Can P1 modules (`eventloop`, `platform`) read `config` synchronously before `main()` / inside `main()` before the async `vfs` and event loop start?
  - **Candidate options**:
    - Option A: Boot-critical project config is synchronous (compiled-in defaults + optional embedded/pre-fetched bootstrap config + CLI/URL args), while user preferences load asynchronously later via `vfs`.
    - Option B: All config loading is async through `vfs`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `main()` startup sequence across desktop, browser (`emcc`), `platform` (`create_window`), `eventloop` (`run`), `renderer` (tier selection), and `loading_screen`.
    - **Affected artifacts / data**: Browser HTML shell / preloader script and packed start archive layout.
    - **Behavioral breakage**: Making boot config async breaks `platform` window creation and `eventloop::fixed_step()`/`max_frame_dt` contract before the loop even runs!
  - **Containment seam (if any)**: Split `ProjectConfig` (sync boot snapshot) from `UserSettings` (async load/save over `user://` with change callbacks).
  - **Tentative pick**: Option A (synchronous boot snapshot for `ProjectConfig` + async `UserSettings` once `vfs` is up).

- **Live mutability & change-notification contract**
  - **Question**: Which config values can change mid-session (requiring subscriber callbacks across subsystems) versus requiring restart/recreation?
  - **Candidate options**:
    - Option A: Immutable startup snapshot for `ProjectConfig` + explicit reactive/observer events only for designated runtime settings (`vsync`, `quality_tier`, `audio_volume`, `fixed_step`).
    - Option B: Every config key is freely mutable at any moment and callers must re-read every frame.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `platform`, `renderer`, `audio`, `physics`, `eventloop` (callers either cache values safely or are forced to poll/handle mid-frame teardown).
    - **Affected artifacts / data**: Editor settings inspector metadata (`restart_required` vs `live`).
    - **Behavioral breakage**: Mutating structural limits (like `max_device_pixel_ratio` or graphics tier) without explicit lifecycle notifications causes torn GPU state or frame-loop glitches.
  - **Containment seam (if any)**: Mark mutability (`boot_only` vs `live`) in config metadata and deliver live changes only at turn boundaries (`on_turn_begin` / frame start).
  - **Tentative pick**: Option A (immutable boot config + explicit turn-boundary notifications for live-mutable settings).
