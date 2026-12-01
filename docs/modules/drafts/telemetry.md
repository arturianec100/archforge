# Module Draft: telemetry

Exploratory pre-contract draft (precedes `docs/modules/telemetry.md`).

- **Identity & placement**
  - **Proposed name**: `telemetry` (alternatives: `metrics`, `crash_report`, `diagnostics_telemetry`)
  - **Roadmap phase(s)**: `P2`, `P12`
  - **Scope**: Lightweight runtime metrics, budget counters (frame timings, memory/WASM heap, draw calls, WASM/bundle download sizes), crash/unhandled-error reporting hooks (bridging `diagnostics`, `logging::check`, and browser `onerror`), and asset-load-order telemetry export (feeding Phase 12 `cooker`/`bundles` splitting).
  - **Non-goals / boundaries**:
    - NOT `diagnostics` (does not capture OS/Emscripten stack traces; calls `diagnostics::stacktrace()`)
    - NOT `logging` (does not implement general log formatting, sinks, or `check`; registers a lightweight hook/sink when enabled)
    - NOT `browser_games_portal` (does not depend on CrazyGames/Poki analytics SDKs directly; exposes generic telemetry events that portal adapters optionally subscribe to)
    - NOT `gizmo` (does not draw on-screen FPS graphs; exposes read-only metric snapshots that `gizmo` or `editor_panels` can display)
  - **Likely dependencies**: `common`, `clock`, `logging`, `diagnostics`, `config`, optional `vfs` (writing dev trace files) and `jsbridge` (browser unhandled error / `performance.memory` hooks)
  - **Likely consumers**: `resource_loader`, `vfs`, `renderer`, `physics`, `bundles`, `loading_screen`, `gizmo`, `browser_games_portal`, `cooker` (consumes exported load-order logs offline)

## 1. Typical features (baseline in popular game engines)
- **Rolling frame & subsystem budget counters**
  - Ring buffers for `frame_dt`, `fixed_step_time`, `render_extract_time`, `renderer_submit_time`, `physics_step_time`, `draw_calls`, `instanced_batches`, `wasm_heap_bytes`, and `active_entities`
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 8 & 12 budget compliance on Nokia 5.4)
    - **Web / headless note**: Zero steady-state allocations (fixed-size ring buffers); runs identically in `doctest` to verify percentile (`p50`/`p95`/`p99`) calculations!
- **Asset-load timeline export (P2 -> P12 bundle splitter feed)**
  - Captures ordered asset-load trace events (`AssetId` / `res://` path, caller tag, start/end timestamps from `clock::monotonic_now()`, byte size, cache hit) and exports JSON/CSV in dev builds for `cooker split`
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 2 & `docs/constraints.md`: debug mode writes asset-load log to cut archives)
    - **Web / headless note**: Tested headlessly with `MemoryVfs` in `doctest`; disabled/stripped cleanly in shipping release WASM unless explicitly enabled.
- **Crash, contract-violation (`check`) & browser fatal-error hooks**
  - Captures `logging::check` violations (deduplicated rate-limited breadcrumb), browser `window.onerror` / `unhandledrejection` / WASM abort hooks via `jsbridge`, and attaches compact context (`build_hash`, `config` diff, last scene ID, recent breadcrumbs, `diagnostics::stacktrace()`)
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 12: crash/error reporting and telemetry hooks)
    - **Web / headless note**: Never transmits PII or external network requests unless an explicit sink is configured (privacy/portal compliance!).
- **Generic gameplay & session event hook (`record_event`)**
  - Fire-and-forget structured key-value events (`level_start`, `level_complete`, `load_duration_ms`, `gpu_tier`) routed to registered `TelemetrySink` adapters (`NullSink`, dev log file, or `browser_games_portal` analytics)
    - **Game 1 relevance**: `required` (Phase 12 portal readiness & startup timing verification)
    - **Web / headless note**: Tested via `FakeTelemetrySink` in `doctest`.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Automated reference-device budget regression profiler (CI trace export)**
  - **What it is**: Exporting a compact Chrome Tracing (`trace_event` JSON) or binary timeline from a short scripted run so developers can inspect exact single-threaded WASM bottlenecks in `chrome://tracing` / Perfetto!
  - **Where seen**: Unreal Insights, Chromium Trace Event, Godot Profiler export.
  - **Value vs cost for archforge**: Writing Chrome Trace JSON from a ring buffer of scoped `ScopedZone("physics")` markers is ~80 lines of code in dev builds and insanely useful when hunting Snapdragon 662 spikes!
  - **Status**: `prototype spike`
- **Adaptive quality-tier downgrade advisor (`BudgetWatchdog`)**
  - **What it is**: Watching rolling `p95` frame times over 5 seconds on mobile WebGL2 and advising `config` / `renderer` (via an opt-in callback) to step down DPR (`max_device_pixel_ratio`) or disable bloom/outlines if the phone thermal-throttles below 30 fps!
  - **Where seen**: Unreal Mobile Scalability / Unity Adaptive Performance (Samsung).
  - **Value vs cost for archforge**: Great resilience against thermal throttling on budget Android phones like Nokia 5.4; easy to expose as an advisory signal without hardcoding policy inside `telemetry`.
  - **Status**: `defer (keep seam)`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Zero-allocation `ARF_STRIP_MESSAGES`-compatible numeric breadcrumb ring**
  - **Concept**: Stores the last 64 engine milestones (`SceneLoaded(hash)`, `BundleFetched(id)`, `ContextLost`, `CheckFailed(file_hash, line)`) in a tiny 1 KB lock-free/loop-thread ring buffer using numeric `hashed_string` IDs and scalar args—zero `std::string` allocations and works seamlessly even when release WASM strips log strings (`ADR-009` `ARF_STRIP_MESSAGES`)!
  - **Why meaningful in this module**: Gives compact, readable crash/error diagnostics from release mobile browsers where full debug symbols or verbose text logs would blow the 5–20 MB download budget!
  - **Prerequisite / seam needed**: `common` `hashed_string` + `ADR-009` `ARF_STRIP_MESSAGES` alignment.
  - **Feasibility**: `cheap experiment`
- **Automated budget-grade evaluator (`Excellent | Good | Normal | Tolerable | Fail`)**
  - **Concept**: Directly encodes `docs/constraints.md`'s exact startup time & download size grade thresholds (`3s/5MB`, `5s/10MB`, `7s/15MB`, `10s/20MB`, `>12s/>24MB`) so automated Playwright/browser smoke tests and dev overlays report the exact grade at boot!
  - **Why meaningful in this module**: Keeps every contributor and AI optimization task anchored to the real reference-device constraints from day one.
  - **Prerequisite / seam needed**: `clock::monotonic_now()` startup marks + `bundles` byte totals.
  - **Feasibility**: `cheap experiment`
- **Self-contained error-report deduplication storm shield**
  - **Concept**: Hashes `(check_site_or_error_id, scene_hash)` in a tiny bloom/set filter so a per-frame bug in a player's browser sends at most 1 error report per unique defect per session rather than DDoSing analytics/portal endpoints 60 times per second!
  - **Why meaningful in this module**: Essential when `ADR-009` keeps the game running smoothly after a non-fatal contract violation instead of crashing on frame 1!
  - **Prerequisite / seam needed**: `ADR-009` `check` hook + tiny session seen-hash table.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Sink abstraction & privacy/network isolation contract (`TelemetrySink`)**
  - **Question**: Does `telemetry` make direct HTTP/analytics calls or embed third-party crash SDKs, OR stay strictly an in-process ring buffer + event emitter forwarding to pluggable `TelemetrySink` adapters?
  - **Candidate options**:
    - Option A: Pure in-process collector + pluggable `TelemetrySink` interface (`NullSink`, `DevFileSink` writing JSON traces via `vfs` on desktop, optional `PortalTelemetrySink` registered by `browser_games_portal` or app code); zero baked-in HTTP clients or third-party SDKs!
    - Option B: Hardcode Sentry/Google Analytics/HTTP fetch inside `telemetry`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `CMake` WASM size, `browser_games_portal`, `jsbridge`, `config`, privacy/consent gate logic.
    - **Affected artifacts / data**: Browser portal compliance (CrazyGames/Poki reject builds making unauthorized external analytics requests or violating GDPR!).
    - **Behavioral breakage**: Hardcoded external endpoints fail CSP/CORS inside portal iframes and bloat WASM binary size.
  - **Containment seam (if any)**: Keep `telemetry` 100% network-agnostic (`TelemetrySink` callback registration via `ADR-007`), letting `browser_games_portal` or app code handle transport.
  - **Tentative pick**: Option A (in-process metrics + pluggable `TelemetrySink`, zero external network code in `telemetry`).

- **Zero-allocation & release-stripping contract (`ScopedMetric` / `record_asset_load`)**
  - **Question**: Can hot engine modules (`renderer`, `physics`, `resource_loader`, `vfs`, `logging::check`) call `telemetry` counters/zones on every frame without heap allocations, thread locks, or shipping bulky string literals in release WASM?
  - **Candidate options**:
    - Option A: Fixed-capacity ring buffers + `hashed_string` / `uint16_t` metric IDs + compile-time switch (`ARF_TELEMETRY_TRACE` for dev Chrome Tracing & detailed asset logs vs minimal release counters/breadcrumbs).
    - Option B: Dynamic `std::string` map lookups and heap-allocated event objects on every frame/asset load.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `renderer`, `physics`, `resource_loader`, `vfs`, `logging`, `loading_screen`, `gizmo`.
    - **Affected artifacts / data**: Release WASM binary size and per-frame GC/allocator jitter on Snapdragon 662!
    - **Behavioral breakage**: If instrumentation allocates `std::string`s per draw/frame, developers end up removing telemetry calls from hot paths—leaving blind spots in production builds!
  - **Containment seam (if any)**: Use lightweight `MetricId` / `ZoneId` compile-time constants and POD structs in `telemetry` headers.
  - **Tentative pick**: Option A (zero-allocation POD ring buffers + compile-time stripped verbose strings in release WASM).

- **Asset-load trace schema stability between `telemetry`/`resource_loader` and `cooker`**
  - **Question**: What exact data schema records runtime asset loading order so offline `cooker split` can slice `bundles` reliably across Phase 2 through Phase 12?
  - **Candidate options**:
    - Option A: Versioned compact JSON-lines / CBOR trace format capturing `{seq, monotonic_ns, phase_tag, caller_asset_id, target_asset_id, virtual_path, byte_size}` emitted cleanly through a single `record_asset_load` API.
    - Option B: Ad-hoc regex-parsed `logging::info` text lines!
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `resource_loader`, `vfs`, `cooker` (bundle splitter), `bundles`, `loading_screen`.
    - **Affected artifacts / data**: Saved CI/QA playthrough traces collected during Phases 4–12.
    - **Behavioral breakage**: Parsing free-form text logs breaks whenever someone tweaks a `logging` message format or runs with `ARF_STRIP_MESSAGES`!
  - **Containment seam (if any)**: Define a dedicated versioned `AssetLoadRecord` struct shared with `cooker`'s splitter tool.
  - **Tentative pick**: Option A (structured versioned `AssetLoadRecord` trace schema independent of human log strings).
