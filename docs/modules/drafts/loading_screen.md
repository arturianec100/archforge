# Module Draft: loading_screen

Exploratory pre-contract draft (precedes `docs/modules/loading_screen.md`).

- **Identity & placement**
  - **Proposed name**: `loading_screen` (alternatives: `preloader`, `boot_screen`, `startup_flow`)
  - **Roadmap phase(s)**: `P12`
  - **Scope**: Pre-scene boot flow and loading screen coordinator: aggregates progress across `bundles` chunk downloads, `resource_loader` asset preloads, and `scene_loader` instantiation; drives a minimal lightweight loading UI usable before full UI/game assets exist; and handles browser context-loss, mobile orientation/portrait warning, and network-retry overlay hooks.
  - **Non-goals / boundaries**:
    - NOT `browser_games_portal` (does not invoke portal SDK `loadingStart`/`loadingStop` or ads directly; exposes clean lifecycle callbacks/states that portal adapters subscribe to!)
    - NOT `bundles` or `resource_loader` (aggregates their progress numbers; does not fetch HTTP chunks or decode assets)
    - NOT `platform` (consumes `WindowResized` / `GraphicsContextLost` events; does not own canvas DOM callbacks)
  - **Likely dependencies**: `common`, `clock`, `logging`, `eventloop`, `platform`, `renderer`, `bundles`, `resource_loader`, `observables`, optional `ui_rml` (once UI pack is ready, or ultra-light `renderer` 2D/HTML shell pre-boot)
  - **Likely consumers**: Game `main` bootstrap, `game_framework` (level-to-level transitions), `browser_games_portal` (progress & ready notifications)

## 1. Typical features (baseline in popular game engines)
- **Aggregated weighted progress tracker (`LoadingProgress`)**
  - Combines multi-stage weights (`BundleDownload`, `AssetDecode`, `SceneInstantiation`, `WarmupDraw`) into monotonic smoothed `[0.0, 1.0]` progress + stage label + byte counts (`downloaded_mb / total_mb`)
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 12: startup time optimization, loading screen, background download progress)
    - **Web / headless note**: Pure state machine tested in `doctest` with `eventloop::FakeLoop` + simulated `bundles`/`resource_loader` steps (verifying monotonic progress and timeout/retry paths).
- **Minimal zero-heavy-asset boot splash / progress bar**
  - Renders cleanly before main game fonts, `.rml` packs, or level bundles have finished downloading (either an embedded tiny shader/quad bar in `renderer` + HTML shell preloader coordination via `jsbridge` before WASM mounts)
    - **Game 1 relevance**: `required` (`docs/constraints.md`: 3–10 s time-to-interactive budget on Nokia 5.4)
    - **Web / headless note**: Must NOT depend on a 5 MB font or large PNG splash image that delays first paint! Works cleanly with `NullRenderer` in tests.
- **Network error retry & recovery UI state**
  - Surfaces clear `UserMessage` prompts when a split bundle fails to fetch on flaky mobile cellular data, offering an interactive `Retry` trigger without crashing or locking the loop (`ADR-009`)
    - **Game 1 relevance**: `required` (mobile browser portal reliability)
    - **Web / headless note**: Tested via simulated `FaultInjectingVfs` / failed chunk download in `doctest`.
- **Browser context-loss & orientation guard hooks**
  - Displays a clean non-destructive overlay when `platform` reports `GraphicsContextLost` (until `GraphicsContextRestored`) or optional portrait/landscape orientation hints on mobile
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 12: mobile browser specifics)
    - **Web / headless note**: Driven purely by `platform::Event` kinds (`WindowResized`, `GraphicsContextLost`, `GraphicsContextRestored`).

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Warmup frame-budgeted shader & texture pre-upload (`PrewarmPass`)**
  - **What it is**: Compiling WebGL2 shader programs and uploading initial GPU buffers spread across 2–4 frames *while* the loading bar smoothly animates from 90% to 100%, instead of freezing the browser tab on a single 800 ms frame spike right when the game starts!
  - **Where seen**: Unreal PSO Precaching / Shader Warmup, custom WebGL2 commercial web engines (PlayCanvas/Babylon).
  - **Value vs cost for archforge**: WebGL2 shader compilation on Adreno 610 (Nokia 5.4) is one of the biggest causes of "first-frame stutter"; slicing warmup inside the loading screen keeps animation smooth and improves perceived startup responsiveness!
  - **Status**: `prototype spike`
- **Interactive / playable micro-toy during level streaming**
  - **What it is**: Keeping an ultra-minimal animated 3D emblem or interactive idle toy alive on `presentation_clock()` while `level1` downloads in background.
  - **Where seen**: Bayonetta/Assassin's Creed loading rooms, Splatoon ink minigames.
  - **Value vs cost for archforge**: Fun polish later, unnecessary for Game 1 once `intro.bundle` boots straight into playable menu/hub in 3–5 s.
  - **Status**: `defer (keep seam)`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Two-stage "HTML Pre-WASM -> Engine Canvas" seamless handoff contract**
  - **Concept**: Defines an explicit handoff point where the tiny HTML/CSS shell loading bar (shown at `t = 0.0 s` while `.wasm` + `intro.bundle` download) hands its exact progress ratio (`0.0 -> 0.5`) seamlessly over to the engine's in-canvas `loading_screen` (`0.5 -> 1.0` during asset decode/shader prewarm) before fading out cleanly—never resetting the progress bar back to 0% or flashing a blank black canvas!
  - **Why meaningful in this module**: Most WASM games show an HTML bar to 100%, flash black for 2 seconds while initializing WebGL/scenes, and sometimes show a *second* engine bar. Seamless single-bar handoff dramatically improves perceived boot speed toward `docs/constraints.md`'s 3–5 s target!
  - **Prerequisite / seam needed**: Lightweight progress handoff state in `jsbridge` / `config` + `renderer` first-frame callback.
  - **Feasibility**: `cheap experiment`
- **Monotonic weighted stage estimator calibrated from `telemetry` history**
  - **Concept**: Stores previous load-stage timings in `cache://` (or baked build weights from `cooker`: `wasm_bytes`, `intro_bytes`, `shader_count`) so the progress bar moves proportionally to real elapsed wall-clock time on the user's device rather than sitting at 99% for 4 seconds during shader compilation!
  - **Why meaningful in this module**: Specifically addresses mobile WebGL shader/decode bottlenecks on Snapdragon 662 without guesswork magic constants.
  - **Prerequisite / seam needed**: `cooker` bundle byte weights + `telemetry` / `clock::monotonic_now()`.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Pre-RmlUI boot dependency rule (`loading_screen` must NOT depend on heavy UI/level assets)**
  - **Question**: Can `loading_screen` boot and draw immediately using only minimal built-in primitives (or HTML shell + 1 tiny embedded shader/quad in `renderer`), OR does it require `ui_rml` + `.ttf` fonts + `.rml` sheets loaded first?
  - **Candidate options**:
    - Option A: Keep the initial boot `loading_screen` self-contained and dependency-light (progress state machine in C++ + minimal embedded vector/quad bar via `renderer` or HTML shell bridge), while allowing later *in-game* level-to-level transitions to mount an optional rich `ui_rml` transition screen if already loaded!
    - Option B: Require full `ui_rml` + full game font + textures loaded before any loading screen can draw.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ui_rml`, `bundles` (what must go into `intro.bundle`), `renderer`, `CMake` startup dependencies.
    - **Affected artifacts / data**: Initial `intro.bundle` download size (`docs/constraints.md` 5 MB Excellent target!) and Time-to-First-Frame!
    - **Behavioral breakage**: Coupling initial loading display to full `ui_rml` fonts/assets puts the heaviest assets onto the critical blocking path before the player even sees a progress bar!
  - **Containment seam (if any)**: Separate `LoadingTracker` (headless state machine + `observables` model) from `LoadingRenderer` (tiny built-in bar at boot, pluggable `ui_rml` overlay for subsequent transitions).
  - **Tentative pick**: Option A (headless `LoadingTracker` + zero-heavy-asset boot renderer / HTML handoff, optional `ui_rml` view for mid-game transitions).

- **Async `Task` transition orchestration & cancellation boundary**
  - **Question**: How do level transitions (`load_next_level`) coordinate unloading the old scene, streaming the required `bundles` chunk, running `scene_loader`, prewarming `renderer`, and handling interruption (`QuitRequested` / `PauseRequested`)?
  - **Candidate options**:
    - Option A: Explicit `LoadingSession` coroutine `Task<expected<LoadedTransition, LoadError>>` driving weighted stages sequentially/parallel via `eventloop::all` while pumping `presentation_clock()` UI frames—cleanly cancellable if the app quits mid-load!
    - Option B: Ad-hoc static boolean flags scattered across `main.cpp` and `game_framework` polling `is_done()` each frame.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `game_framework`, `scene_loader`, `bundles`, `browser_games_portal` (portal `loadingStart` / `loadingStop` pairing!), `renderer`.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Scattered flags frequently mismatch portal `loadingStart`/`loadingStop` calls on error/retry or overlap two concurrent level loads if triggered twice!
  - **Containment seam (if any)**: Enforce single active `LoadingSession` guard inside `loading_screen` with guaranteed RAII completion/error callback for `browser_games_portal`.
  - **Tentative pick**: Option A (single active coroutine-driven `LoadingSession` with clean RAII lifecycle events).
