# Module Draft: scene

Exploratory pre-contract draft (precedes `docs/modules/scene.md`).

- **Identity & placement**
  - **Proposed name**: `scene` (alternatives: `render_transform`, `transform_interp`, `spatial_interp`)
  - **Roadmap phase(s)**: `P5` (currently listed in `docs/modules/README.md` with contract not written yet)
  - **Scope**: Render-state rules for transforms — managing previous and current transform states across simulation ticks, computing interpolated world/local transforms using `eventloop::alpha(clock)`, and handling `teleport` flags so discontinuous snaps never smear across frames.
  - **Non-goals / boundaries**:
    - NOT `math` (does not define the `Transform` value type or SoA SIMD compose/interpolation math kernels; calls them)
    - NOT `ecs` (does not own entity creation, parent/child `Children` hierarchy, `World` command buffers, or general component storage)
    - NOT `scene_loader` (does not load/save JSON/CBOR scenes or instantiate prefabs)
    - NOT `render_extract` (does not perform frustum culling or build `renderer` draw batches)
  - **Likely dependencies**: `common`, `math`, `eventloop` (reads `alpha(Clock&)`), `clock`
  - **Likely consumers**: `ecs` (transform sync phase), `render_extract`, `physics` (syncs rigid-body poses to `scene` transform state), `third_person_camera`, `editor_viewport`, `game_framework`

## 1. Typical features (baseline in popular game engines)
- **Fixed-step previous/current transform buffering**
  - Stores `prev` and `curr` `math::Transform` per tracked transform entry; rotates `prev = curr` before fixed simulation updates so rendering always interpolates smoothly between the two latest discrete states
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 6: interpolation between physics steps for smooth rendering)
    - **Web / headless note**: Pure deterministic math driven by explicit `alpha` or `eventloop::FakeLoop` in `doctest`; works identically in WASM and headless CI.
- **Teleport / snap suppression (`teleport(id)` / `TeleportFlag`)**
  - Marks a transform as teleported on the current tick so `prev` snaps to `curr` (avoiding unwanted sweeping trails or camera/character rubber-banding across portals, respawns, or level loads)
    - **Game 1 relevance**: `required` (respawns, editor drag snaps, camera cuts, level initialization)
    - **Web / headless note**: Verified cleanly in unit tests (`alpha = 0.5` after teleport yields exact new `curr`, not midpoint).
- **Batch SoA transform interpolation**
  - Feeds contiguous arrays of `prev` and `curr` transforms + `alpha` into `math` SoA interpolation kernels to produce smooth render transforms in cache-friendly passes
    - **Game 1 relevance**: `required` (mobile WASM performance on Snapdragon 662)
    - **Web / headless note**: Zero heap allocations per frame; runs single-threaded with WASM SIMD128 friendliness.
- **Dirty/moving vs static transform partition**
  - Separates static world props (no interpolation needed, `prev == curr`) from dynamic moving transforms so stationary geometry costs zero interpolation CPU per frame
    - **Game 1 relevance**: `nice-to-have` (huge win on mobile scenes with many static props)
    - **Web / headless note**: Tested headlessly by checking zero work / unchanged outputs for unmoved transforms.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Selective per-channel interpolation mask (position/rotation/scale independently)**
  - **What it is**: Allowing an entity to teleport orientation instantly (e.g., snapped facing) while still smoothly interpolating position, or disabling interpolation for step-wise pixel/grid animations.
  - **Where seen**: Custom networked/fighting-game smoothing plugins and Godot `Node3D::reset_physics_interpolation` extensions.
  - **Value vs cost for archforge**: Small bitmask per entry (`TeleportMask`) if needed, though whole-transform teleport covers 99% of Game 1 cases.
  - **Status**: `defer (keep seam)`
- **Extrapolation / velocity-guided fallback mode**
  - **What it is**: Optional forward prediction when rendering slightly ahead of a paused or network-delayed tick rather than strictly interpolating `[prev, curr]`.
  - **Where seen**: Multiplayer client-side prediction plugins (Unity Netcode, Photon).
  - **Value vs cost for archforge**: Introduces overshoot artifacts in singleplayer; only relevant once future MMO/network sync lands (§5 of roadmap).
  - **Status**: `out of scope` (keep `RenderTransform` decoupled so networking can swap policy later)

## 3. Unseen features (absent from popular engines, meaningful here)
- **Zero-step-skipping latch invariant across `0..N` fixed steps per frame**
  - **Concept**: Explicit state-machine rule handling the edge case where a high-refresh screen (120Hz) renders *multiple* frames with `0` fixed physics ticks between them, vs a slow mobile frame (20Hz) running `3` fixed ticks in one turn—ensuring `teleport()` stays latched across 0-tick render frames until the next render actually observes the snap (or until fixed ticks advance cleanly without losing the teleport!).
  - **Why meaningful in this module**: Most naive engines clear `teleport = false` inside `on_fixed` OR inside `on_frame`, causing either smeared ghost frames (when cleared before render sees it) or 1-frame snap glitches (when cleared during 0-tick frames). Making the latch rule an explicit contract test (`B1..Bn`) eliminates a classic subtle jitter bug!
  - **Prerequisite / seam needed**: `eventloop` turn-phase ordering (`on_fixed` -> `on_frame` with `alpha(clock)`).
  - **Feasibility**: `cheap experiment`
- **Pausing & time-scale immunity test matrix (`Clock` parity)**
  - **Concept**: Different transform groups bind to `simulation_clock()` vs `presentation_clock()` so pausing simulation (`clock::pause_set`) freezes interpolated gameplay characters crisply at their exact frozen `alpha` without snapping back to `prev` or forward to `curr`, while UI/presentation animations keep interpolating smoothly!
  - **Why meaningful in this module**: Directly exploits `archforge`'s explicit multi-clock model (`clock.md`)—most engines snap or jitter when `timeScale = 0` or paused!
  - **Prerequisite / seam needed**: `clock` (`simulation_clock()`, `presentation_clock()`) + `eventloop::alpha(Clock&)`.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Local-space vs world-space interpolation order in parent-child hierarchies**
  - **Question**: Does `scene` interpolate each entity's local `Transform` (`prev_local`, `curr_local`) and then compose parent->child world matrices for rendering, OR interpolate baked world-space transforms directly?
  - **Candidate options**:
    - Option A: Interpolate `local` `Transform`s (or independent local/world policy where root/physics-driven bodies interpolate directly and attached children inherit interpolated parent world transform composed via `math` SoA).
    - Option B: Interpolate final world transforms independently for every entity.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ecs` hierarchy propagation, `render_extract`, `third_person_camera` (attached to moving character!), `editor_viewport`, `rigging`.
    - **Affected artifacts / data**: None on disk, but fundamentally alters transform sync pipeline ordering (`interpolate -> compose` vs `compose -> interpolate`).
    - **Behavioral breakage**: World-space linear interpolation of a rotating parent's child weapon/camera causes the child to shrink inward on chords and drift off its socket!
  - **Containment seam (if any)**: Keep `InterpolatedTransform` output contract as world `mat4` / `Transform` consumed by `render_extract`, while defining `scene`'s update step explicitly relative to `ecs` hierarchy composition.
  - **Tentative pick**: Option A (interpolate local `Transform`s, then run `math` SoA hierarchy composition to yield smooth world matrices for `render_extract`).

- **Fixed-step vs per-frame mutation ownership (`who writes curr` contract)**
  - **Question**: Which update stages may mutate a `scene`-tracked transform (`on_fixed` vs `on_frame`), and what happens if gameplay code modifies a transform inside `on_frame`?
  - **Candidate options**:
    - Option A: Explicit transform mode or rule: fixed-step transforms (physics/gameplay simulation) snapshot `prev = curr` at the start of each fixed step batch/tick, and interpolate via `alpha(simulation_clock())`; presentation/frame-rate transforms (or paused editor edits) snap `prev = curr` immediately (effectively `alpha = 1`, no lag).
    - Option B: Unconstrained writes from any stage at any time with automatic guessing.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `physics`, `character_controller`, `game_framework`, `third_person_camera`, `editor_viewport`, `tween`.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Mixing fixed-step and frame-step writes onto the same buffered transform creates 1-frame rubber-banding or half-speed sluggishness!
  - **Containment seam (if any)**: Separate `set_fixed_transform` (interpolated) vs `snap_transform` / `teleport` (immediate both `prev` and `curr`), plus `InterpolationMode` (`FixedStep` vs `Immediate`).
  - **Tentative pick**: Option A (explicit `FixedStep` interpolated vs `Immediate`/teleported transform semantics tied to a `Clock&`).

- **Storage ownership (`ecs` component vs dense `scene` table)**
  - **Question**: Does `scene` store `prev`/`curr`/`interp` state inside its own SoA pool referenced by `Handle<RenderTransformTag>` (so `scene` remains usable standalone without `ecs`), or solely as `ecs` components?
  - **Candidate options**:
    - Option A: `scene` owns a dense SoA `TransformStore` (keyed by `Handle`, usable standalone in `doctest` and without forcing `ecs` into `scene`'s dependency column per `docs/modules/README.md`!), which `ecs` / `render_extract` integrates seamlessly via handles/indices.
    - Option B: Put `PrevTransform` directly inside `ecs` and make `scene` depend on `ecs`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `docs/modules/README.md` dependency DAG (`scene` currently depends only on `math, eventloop, common`, NOT `ecs`!), `ecs`, `render_extract`, `third_person_camera`.
    - **Affected artifacts / data**: Module packs and test harnesses (`scene` tests become tied to `ecs::World`).
    - **Behavioral breakage**: Reverses the dependency direction between `scene` and `ecs` across the engine.
  - **Containment seam (if any)**: Keep `scene`'s `TransformPool` / `TransformState` independent of `ecs`, operating on dense SoA spans (`math`) and opaque handles.
  - **Tentative pick**: Option A (dense SoA `scene` transform buffer/rules independent of `ecs`, preserving `docs/modules/README.md` dependency order).
