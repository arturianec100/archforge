# Module Draft: observables

Exploratory pre-contract draft (precedes `docs/modules/observables.md`).

- **Identity & placement**
  - **Proposed name**: `observables` (alternatives: `reactive`, `signals`, `state_react`)
  - **Roadmap phase(s)**: `P9`
  - **Scope**: Reflection-backed reactive state layer (MobX / Signals style): `Observable<T>` values, `Computed<T>` derived nodes with automatic dependency tracking, reactive collections, batched transactions, and change subscriptions — strictly headless and independent of RmlUI or rendering.
  - **Non-goals / boundaries**:
    - NOT `ui_rml` (does not create DOM elements, diff virtual trees, or know about CSS/widgets)
    - NOT `reflection` (builds reactivity over reflected fields/types; does not own the type registry)
    - NOT `ecs` (reactive UI/editor state; does not replace high-throughput ECS component storage for thousands of entities)
  - **Likely dependencies**: `common`, `logging`, `reflection`, optional `eventloop` (deferred/frame-batched reaction flush if needed)
  - **Likely consumers**: `ui_rml`, `editor_state`, `editor_panels`, `loading_screen`, `game_framework` (HUD/menu state models)

## 1. Typical features (baseline in popular game engines)
- **Observable values (`Observable<T>`) & automatic dependency tracking**
  - Reading an `Observable` inside a `Computed` or `Reaction` automatically registers the edge; writing a different value marks downstream computeds dirty without manual `subscribe()` wiring per dependency
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 9: MobX-like reactive observables)
    - **Web / headless note**: Pure C++ in-memory graph; completely headless and verifiable with `doctest` immediately after P2 (`_GLOBAL_ROADMAP.md` §4).
- **Lazy memoized `Computed<T>` nodes**
  - Re-evaluates only when read *and* an upstream dependency actually changed (push-dirty, pull-evaluate), avoiding wasted work when UI panels are hidden or collapsed
    - **Game 1 relevance**: `required`
    - **Web / headless note**: Critical on single-threaded mobile WASM so hidden HUD/editor panels pay zero CPU cost on state mutations.
- **Batched transactions / actions (`transaction(...)`)**
  - Mutating multiple fields (e.g., `hp`, `max_hp`, `shield`) inside a transaction defers reaction callbacks until the outermost transaction exits, preventing inconsistent intermediate states ("glitches")
    - **Game 1 relevance**: `required`
    - **Web / headless note**: Deterministic single-threaded stack-scoped transaction depth counter.
- **Reflection-bridged reactive structs (`ObservableRef` / `watch_field`)**
  - Observing fields of a reflected struct or `ObservableObject` seamlessly in `editor_panels` and `ui_rml` without hand-writing boilerplate events for every property
    - **Game 1 relevance**: `required` (Phase 9 HUD/settings & Phase 10 inspector bindings)
    - **Web / headless note**: Strips debug dependency names in release WASM builds.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Fine-grained `ObservableVector<T>` / keyed diff stream (`ListPatch`)**
  - **What it is**: Observable collections emitting granular `Insert(idx)`, `Remove(idx)`, `Move(from, to)`, `Replace(idx)` diffs so `ui_rml` / `editor_panels` scene trees update only changed rows instead of tearing down and rebuilding a 500-node tree widget!
  - **Where seen**: MobX observable arrays, SolidJS `<For>`, React/RmlUI custom keyed-list adapters.
  - **Value vs cost for archforge**: Huge performance win for `editor_panels` scene tree and Game 1 inventory/quest lists on mobile; straightforward if kept as a clean wrapper over `std::vector`.
  - **Status**: `prototype spike`
- **Reactive dependency-graph cycle & infinite-reaction detector**
  - **What it is**: Automatic detection when a `Reaction` mutates one of its own upstream dependencies past a loop cap (e.g., 32 iterations) or creates a `Computed` cycle, logging the exact node chain via `check` (`ADR-009`) instead of hanging the browser tab!
  - **Where seen**: MobX `MAX_REACTION_ITERATIONS`, SolidJS/Vue dev cycle diagnostics.
  - **Value vs cost for archforge**: Prevents infinite loops from freezing single-threaded `wasm32` tabs (`ADR-009` safety).
  - **Status**: `prototype spike`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Zero-allocation fixed-slot reactive graph (`SignalArena`)**
  - **Concept**: Reactive nodes and dependency edges live in stable slot pools (`Handle<SignalTag>`) with small-buffer dependency bitsets/inline arrays rather than `std::shared_ptr` + `std::unordered_set` per observable field.
  - **Why meaningful in this module**: Standard JS MobX / C++ signal libs allocate heavily per field subscription; compact flat tables minimize WASM heap fragmentation and keep Snapdragon 662 cache usage tight.
  - **Prerequisite / seam needed**: `common` `Handle` / flat containers (`ADR-004`).
  - **Feasibility**: `needs spike`
- **ECS-to-Observable view bridge (`ecs_bridge` / dirty-component mirror)**
  - **Concept**: Explicit lightweight adapter allowing a HUD `Computed` to subscribe to a specific `ecs::Entity` component (like `PlayerHealth`), updating only when that entity's component changes or dies—bridging high-speed non-reactive ECS with reactive UI cleanly without forcing all 10,000 ECS components to carry observer lists!
  - **Why meaningful in this module**: Solves the classic architectural tension between fast data-oriented ECS (`ecs`) and reactive MVVM/MobX UI (`ui_rml`).
  - **Prerequisite / seam needed**: `ecs` `Entity` liveness check + per-frame/dirty sync point.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Glitch-free push-pull propagation & transaction timing contract**
  - **Question**: When an `Observable` changes, do `Reaction` subscribers fire synchronously on every write, at transaction end, or deferred once per frame before UI render?
  - **Candidate options**:
    - Option A: Push-dirty immediately (`Computed` marks dirty cleanly with diamond glitch freedom), `Reaction` callbacks flush synchronously at the end of the outermost `transaction(...)` (or immediately if outside a transaction), with an explicit `autorun_on_frame` / batched UI flush option for `ui_rml`.
    - Option B: Unbatched eager callbacks on every single field setter, OR purely frame-end deferred flush everywhere.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ui_rml`, `editor_panels`, `editor_state`, `game_framework` UI models, all `observables` tests.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Eager unbatched callbacks fire intermediate broken invariants (`hp > new_max_hp`) and re-evaluate diamond graphs exponentially; purely frame-end flush breaks synchronous unit tests and logic expecting `Computed` + `Reaction` to stay consistent right after an action!
  - **Containment seam (if any)**: Standard `transaction([&]{ ... })` scope + `Computed` pull-on-read (always consistent immediately on read!), while `ui_rml` explicitly batches DOM patching in a frame-stage reaction!
  - **Tentative pick**: Option A (push-dirty pull-`Computed`, synchronous transaction-scoped reactions + explicit batched frame reaction mode for UI patching).

- **Observable exposure model (explicit `Observable<T>` wrapper vs reflected struct proxy)**
  - **Question**: Do game view-models and editor adapters wrap reactive fields in `Observable<T>`, or use plain reflected POD structs mutated through a reactive store/proxy?
  - **Candidate options**:
    - Option A: Explicit `Observable<T>` / `Computed<T>` / `ObservableVector<T>` value types for UI/editor state models (reflection-aware so `serialization` and `editor_panels` inspect `Observable<T>` seamlessly as `T`), plus `ObservableField` adapters for plain reflected ECS/config objects edited by `editor_panels`.
    - Option B: Mutate plain C++ structs magically via reflection proxies everywhere.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ui_rml`, `editor_panels`, `editor_state`, `game_framework` view-models, `reflection`, `serialization`.
    - **Affected artifacts / data**: View-model header declarations and binding DSL across every UI screen.
    - **Behavioral breakage**: Plain structs cannot notify `Computed` readers on direct C++ `model.hp -= 10;` reads/writes without tracking `get()`/`set()` accessors!
  - **Containment seam (if any)**: Keep `Observable<T>` clean, lightweight, and transparent to `reflection`/`serialization`, while providing `observe_reflected_property(...)` for plain ECS/config structs modified via `editor_panels` / `tween`.
  - **Tentative pick**: Option A (`Observable<T>` / `Computed<T>` for reactive state models + reflected field bridge for external plain structs).

- **Subscription & `Observable` lifetime / dangling-reference safety**
  - **Question**: What happens when a `Computed` or `Reaction` is destroyed while upstream `Observable`s live on, OR an upstream `Observable` is destroyed while a `Computed` still points to it?
  - **Candidate options**:
    - Option A: Explicit RAII `ReactionHandle` / `Computed` destructors unlink bidirectionally (or use weak generational node IDs in `SignalArena`) on the loop thread—zero dangling pointers in either destruction order (`eventloop` B8/B9 style).
    - Option B: Raw observer pointer lists expecting callers to manually unsubscribe in exact reverse construction order.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ui_rml` (mounting/unmounting components dynamically!), `editor_panels` (inspecting deleted entities!), `game_framework`.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: UI components mount/unmount in arbitrary orders relative to long-lived game state; one-sided raw pointers guarantee use-after-free crashes when closing panels or changing scenes!
  - **Containment seam (if any)**: Make bidirectional unlinking (or generational slot handles) mandatory in `Observable`/`Computed`/`Reaction` destructors from day one.
  - **Tentative pick**: Option A (safe bidirectional/generational RAII unlinking, loop-thread-only).
