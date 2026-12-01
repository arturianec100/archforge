# Module Draft: third_person_camera

Exploratory pre-contract draft (precedes `docs/modules/third_person_camera.md`).

- **Identity & placement**
  - **Proposed name**: `third_person_camera` (alternatives: `camera_rig`, `orbit_camera`, `player_camera`)
  - **Roadmap phase(s)**: `P11`
  - **Scope**: Third-person follow and orbit camera controller: target tracking with smooth framing/offset damping, yaw/pitch orbit bounds, physics collision avoidance (spring-arm sweep/raycast against world geometry), and smooth camera-mode/cutscene transitions.
  - **Non-goals / boundaries**:
    - NOT `renderer` (does not define GPU projection matrices, render targets, or frustum culling; writes the computed world `Transform` and FOV to an `ecs` `CameraComponent`)
    - NOT `editor_viewport` (does not implement free-fly editor navigation or gizmos)
    - NOT `input` (consumes look-delta / zoom / recenter `CameraCommand` inputs rather than polling raw mouse/touch hardware)
  - **Likely dependencies**: `common`, `math`, `clock`, `ecs`, `scene`, `physics`, `reflection`, optional `gizmo` (spring-arm & collision debug draw)
  - **Likely consumers**: `game_framework`, `render_extract` (reads the resulting `CameraComponent` & `Transform`), `editor_panels` (tunes camera rig parameters)

## 1. Typical features (baseline in popular game engines)
- **Orbit yaw/pitch & target follow with damped smoothing**
  - Smooth framerate-independent `damp` (`math`) tracking of target position (with vertical deadzone/stair smoothing so tiny steps don't bob the horizon!), configurable shoulder/pivot offset, pitch clamping, distance zoom
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 11: third-person camera follow/orbit)
    - **Web / headless note**: Pure CPU math + `physics` queries; tested headlessly in `doctest` with `NullPhysics` scripted ray/sphere-cast hits and `eventloop::FakeLoop`.
- **Physics spring-arm collision avoidance**
  - Sphere-cast (radius ~0.2–0.3 m, never infinitesimal ray!) from pivot toward desired camera position against world collision layers (ignoring player capsule and trigger volumes!), snapping inward immediately on obstruction and recovering outward smoothly with configurable lag
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 11: collision)
    - **Web / headless note**: Uses `physics::shape_cast` (single-threaded on `wasm32`, < 0.05 ms per frame).
- **Smooth camera state / mode blending & hard cut support**
  - Blend smoothly between `Exploration`, `Aim/Focus`, `DialogueTarget`, or `Cutscene` rig presets (interpolating offset, FOV, distance), plus explicit `snap_cut()` (`scene::teleport`) when teleporting across scenes or portals
    - **Game 1 relevance**: `required` (dialogue framing, checkpoints, transitions)
    - **Web / headless note**: Runs on `simulation_clock()` (or configurable `Clock&` so pause-menu inspect cams can keep orbiting if desired).
- **Camera-relative movement basis helper**
  - Exposes flattened XZ forward/right basis vectors derived from active camera yaw so `game_framework` maps player WASD/thumbstick input cleanly relative to where the camera is looking
    - **Game 1 relevance**: `required` (standard third-person controls)
    - **Web / headless note**: Pure `math` helpers.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Wind-Waker-style soft obstacle occlusion fade / predictive whisker probes**
  - **What it is**: Casting secondary whisker probes slightly ahead/beside the spring arm to anticipate corners smoothly, plus reporting near-camera occluding objects (or fading the player mesh cleanly via material opacity when camera pulls ultra-close in tight corners).
  - **Where seen**: Cinemachine Collider (Unity), Unreal SpringArm + occlusion fade plugins, Nintendo 3D Zelda camera heuristics.
  - **Value vs cost for archforge**: Very fitting for a Wind Waker-inspired third-person Game 1! Distance-based player fade hook (`near_camera_fade` float output) is tiny and avoids claustrophobic wall clipping.
  - **Status**: `prototype spike`
- **Target lock-on / interest-point framing bias**
  - **What it is**: Gently biasing orbit yaw/pitch and FOV to keep both the player and a locked/highlighted POI (`Interactable`, boss, landmark) nicely framed on screen.
  - **Where seen**: Zelda Z-targeting, Cinemachine TargetGroup.
  - **Value vs cost for archforge**: Small pure-math framing module layered cleanly if combat/exploration lock-on is added in Game 1.
  - **Status**: `defer (keep seam)`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Interpolated-target evaluation phase eliminating "1-frame character jitter"**
  - **Concept**: Explicitly defines camera evaluation *after* `scene` interpolates the player's visual render position (`alpha(simulation_clock())`), computing the camera transform cleanly at render rate (`on_frame` with `damp(dt)`) around the character's smooth interpolated pivot rather than the jagged uninterpolated fixed-step physics position!
  - **Why meaningful in this module**: Reading uninterpolated physics positions inside a render-rate camera (or vice versa) causes subtle micro-stutter on 120Hz desktop monitors and uneven mobile browser frames—solving the phase contract explicitly in `third_person_camera` guarantees silky smooth framing.
  - **Prerequisite / seam needed**: `scene` interpolated world position getter + explicit phase ordering before `render_extract`.
  - **Feasibility**: `cheap experiment`
- **Headless corner-trap & rapid-obstruction regression suite (`doctest`)**
  - **Concept**: Automated `doctest` scenarios running `CameraRig` against `NullPhysics` / real Jolt walls (walking backward into a wall, narrow corridor, thin fence post triggering anti-popping hysteresis, teleport snap) asserting zero camera penetration behind walls and bounded smooth recovery rates.
  - **Why meaningful in this module**: Camera clipping bugs usually hide until QA plays awkward level geometry; scripted unit scenarios catch regressions permanently.
  - **Prerequisite / seam needed**: `NullPhysics` `shape_cast` mock + `eventloop::FakeLoop`.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Evaluation timing (`on_frame` post-interpolation vs `on_fixed` physics-locked)**
  - **Question**: Does `third_person_camera` update at render frame rate (`on_frame` reading the target's `scene`-interpolated position, writing directly with `scene::teleport` / immediate render transform) OR run inside `on_fixed` and rely on `scene` camera interpolation?
  - **Candidate options**:
    - Option A: Update orbit look input & spring-arm smoothing at render rate (`on_frame` with `Clock::dt()` right after `scene` interpolates the player, writing final camera transform immediately before `render_extract`), giving zero mouse-look latency even at 120–144Hz and zero target jitter!
    - Option B: Run camera look and spring-arm strictly inside `on_fixed` (60Hz) and interpolate the camera matrix with `scene`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ecs` phase ordering, `scene`, `input` (mouse-delta accumulation per frame vs per fixed tick!), `game_framework`, `render_extract`.
    - **Affected artifacts / data**: None on disk, but fundamentally alters mouse-look feel and target-follow jitter behavior.
    - **Behavioral breakage**: Running mouse look inside `on_fixed` introduces up to 16 ms look lag and stutters on 0-step high-refresh frames; updating on `on_frame` requires `physics` queries (`shape_cast`) to read latest fixed-step collider positions cleanly (which Jolt supports safely post-step!).
  - **Containment seam (if any)**: Keep `CameraRig::update(dt, target_pos, CameraCommand, PhysicsWorld&)` purely explicit about the `target_pos` passed in and `dt` used, scheduled right after `scene` transform interpolation before `render_extract`.
  - **Tentative pick**: Option A (frame-rate update over `scene`-interpolated target pose for crisp zero-latency mouse/touch orbit and smooth high-refresh rendering).

- **Input & authority decoupling (`CameraCommand` vs direct `input` / `ecs` coupling)**
  - **Question**: Does `third_person_camera` read mouse/touch/gamepad inputs directly, or consume an explicit `CameraCommand` (look yaw/pitch delta, zoom delta, recenter) fed by `game_framework`?
  - **Candidate options**:
    - Option A: Consume a pure `CameraCommand` struct (plus reflected `CameraRigConfig` + target `Entity`) with explicit `set_orbit_angles` / `blend_to_preset` overrides for cutscenes and lock-on.
    - Option B: Hardcode `input` polling inside `third_person_camera`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `input`, `game_framework`, `ui_rml` (locking look while menus/dialogues open!), `editor_viewport`, automated headless tests.
    - **Affected artifacts / data**: Control sensitivity settings (`config` / `savegame`).
    - **Behavioral breakage**: Hardcoding `input` prevents cutscenes, pause menus, touch virtual joysticks (mobile right-half drag!), and headless tests from driving or freezing camera orbit cleanly.
  - **Containment seam (if any)**: Keep `CameraRig` decoupled from `input` via `CameraCommand`.
  - **Tentative pick**: Option A (pure `CameraCommand` input struct decoupled from `input`).

- **Collision layer & ignore-target contract with `physics`**
  - **Question**: Which physics layers block the camera spring arm, and how are the player character + attached props excluded?
  - **Candidate options**:
    - Option A: Require an explicit `CameraCollisionMask` (`WorldStatic | Blocking`, excluding `Trigger`, `Player`, `WaterSurface`, `Pickup`) plus an ignored entity/body filter passed to `physics::shape_cast`.
    - Option B: Default "collide with everything" raycast.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `physics` (layer mask filtering & `IgnoreBody` predicate), `scene_loader`, `game_framework`, `character_controller`.
    - **Affected artifacts / data**: Level trigger volumes, water planes, and props across all scenes!
    - **Behavioral breakage**: Colliding with triggers, pickups, or the player's own held sword causes violent sudden camera zoom-in pops during gameplay!
  - **Containment seam (if any)**: Make `collision_mask` and `ignore_bodies` explicit fields on `CameraRigConfig` / query context from day one.
  - **Tentative pick**: Option A (explicit `CameraCollisionMask` + ignored target bodies passed into `physics::shape_cast`).
