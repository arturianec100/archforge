# Module Draft: character_controller

Exploratory pre-contract draft (precedes `docs/modules/character_controller.md`).

- **Identity & placement**
  - **Proposed name**: `character_controller` (alternatives: `character_physics`, `kinematic_char`, `mover`)
  - **Roadmap phase(s)**: `P6`, `P11`
  - **Scope**: Third-person physics character controller built on `physics`: capsule/virtual-shape collide-and-slide movement, slope limit enforcement, stair/step-up and step-down, ground/wall/ledge contact classification, moving platform inheritance, and dynamic rigid-body push impulses.
  - **Non-goals / boundaries**:
    - NOT `physics` (does not own Jolt's `PhysicsSystem` or general rigid body simulation)
    - NOT `third_person_camera` (does not control camera orbit, zoom, or camera-vs-world collision; exposes character position/orientation/ground velocity that the camera observes)
    - NOT `input` or `game_framework` (does not read keyboard/gamepad bindings directly or define jump stamina/combat states; consumes an abstract `MoveIntent` vector/flags)
  - **Likely dependencies**: `common`, `math`, `clock`, `physics`, `ecs`, `scene`, `reflection`, optional `gizmo`
  - **Likely consumers**: `game_framework`, `third_person_camera` (reads grounded state & smoothed root position), `rigging` (drives walk/run/fall animation parameters), `editor_panels`

## 1. Typical features (baseline in popular game engines)
- **Collide-and-slide capsule locomotion (`move(intent, dt)`)**
  - Multi-iteration sweep-and-slide against world geometry (`Static`, `Kinematic`, `Dynamic` layers), preventing snagging on bevels, seams, and shallow corners
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 6 & 11 third-person exploration)
    - **Web / headless note**: Runs on `eventloop::on_fixed` fixed step; tested headlessly against real `physics` Jolt fixtures and mocked `NullPhysics` sweep queries in `doctest`.
- **Slope limits, step-up & ground snapping**
  - Configurable `max_slope_angle`, `step_up_height`, `step_down_snap` (keeps feet planted running down gentle slopes instead of hopping), and `skin_width`
    - **Game 1 relevance**: `required`
    - **Web / headless note**: Deterministic per fixed tick regardless of render framerate!
- **Ground, ceiling & wall contact state (`GroundState`)**
  - Exposes `OnGround`, `OnSteepSlope`, `InAir`, ground normal, ground surface material/entity handle, ground velocity, and coyote-time-ready timestamps
    - **Game 1 relevance**: `required` (jump windows, slope sliding, footstep material sounds in Phase 7)
    - **Web / headless note**: Pure state struct inspected trivially in `doctest`.
- **Moving platform attachment & dynamic body pushing**
  - Rides translating/rotating kinematic platforms smoothly without slipping off; applies controlled push impulses to lighter `Dynamic` rigid bodies (crates/barrels) and resists crushing
    - **Game 1 relevance**: `required` (classic Wind Waker-style puzzle platforms and pushable objects)
    - **Web / headless note**: Integrates cleanly with `scene` interpolation so riding a moving platform doesn't jitter at 120Hz or 30Hz.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **One-way platforms, wall-run / ledge-grab / mantle probe helpers**
  - **What it is**: Built-in secondary shape probes ahead/above the capsule to detect climbable ledges, vaultable waist-high obstacles, or pass-through platforms.
  - **Where seen**: Kinematic Character Controller (Unity Asset Store), Unreal CharacterMovementComponent extensions.
  - **Value vs cost for archforge**: Very relevant for third-person exploration in Game 1 (`P11`), easy to layer as optional queries on top of the core capsule sweep without bloating the base contract.
  - **Status**: `prototype spike`
- **Root-motion physics-constrained blending**
  - **What it is**: Accepting an animation root-motion displacement delta from `rigging` and resolving it through the collide-and-slide solver (clamping/sliding against walls instead of clipping through geometry).
  - **Where seen**: Unreal Root Motion + CMC, Unity `OnAnimatorMove` + `CharacterController`.
  - **Value vs cost for archforge**: `_GLOBAL_ROADMAP.md` marks root motion optional in Phase 7; keeping `MoveInput` / `DesiredDisplacement` as the controller's input seam makes supporting optional root motion zero extra coupling!
  - **Status**: `defer (keep seam)`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Zero-jitter platform-relative `scene` interpolation lock**
  - **Concept**: When standing on a moving platform, explicitly carries both `prev` and `curr` platform motion across `scene` transform updates so the rendered character stays rock-solid relative to the platform deck even on uneven mobile browser frame times (`alpha(simulation_clock())`), rather than drifting 1 sub-frame ahead/behind the platform!
  - **Why meaningful in this module**: Even major engines (Unreal/Unity) frequently suffer 1-frame visual jitter between a fast moving elevator and a third-person character standing on it unless hand-patched.
  - **Prerequisite / seam needed**: `scene` transform sync hook + moving platform `Entity` / velocity handle.
  - **Feasibility**: `cheap experiment`
- **Headless deterministic obstacle-course regression suite (`doctest`)**
  - **Concept**: A built-in suite of synthetic geometry scenarios (44° vs 46° slopes, 0.3 m stairs, rotating turntable platform, low ceiling wedge, pushing a 10 kg vs 500 kg crate) run in milliseconds in headless `doctest` on GCC, Clang, and Emscripten.
  - **Why meaningful in this module**: Character controllers are notorious for breaking old corner cases when tweaking one threshold; running an automated geometry obstacle suite in CI catches sliding/tunneling regressions immediately.
  - **Prerequisite / seam needed**: Headless Jolt `PhysicsWorld` + `eventloop::FakeLoop`.
  - **Feasibility**: `cheap experiment`
- **Automated `gizmo` contact & trajectory breadcrumb ribbon**
  - **Concept**: Optional dev toggle drawing the character's last N fixed-step capsule sweeps, ground contact normals, slope-reject vectors, and step-up probes colored by contact type.
  - **Why meaningful in this module**: Makes tuning feel/physics invariants immediately visual in `editor_viewport` without printf debugging.
  - **Prerequisite / seam needed**: `gizmo` (`FixedStep` lifetime).
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Controller architecture: Kinematic virtual sweep-and-slide vs Dynamic physics rigid-body**
  - **Question**: Is the character a kinematic swept capsule (custom/Jolt `CharacterVirtual` style resolving contacts explicitly without dynamic solver inertia) or a physical dynamic capsule driven by forces/PID motors?
  - **Candidate options**:
    - Option A: Kinematic swept capsule (`CharacterVirtual`-style collide-and-slide built via `physics` shape casts/overlaps, or wrapped inside `physics`'s Jolt boundary), with explicit tunable gravity, slope slide, instant snappy stops, and deterministic step-up.
    - Option B: Dynamic rigid body with locked rotation + spring/force movement.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `game_framework` (jump/dash/knockback feel), `third_person_camera`, `physics` (pushing forces, platform collision), `rigging` (velocity/grounded signals), `scene_loader` (character prefab components).
    - **Affected artifacts / data**: Level stair heights, ramp angles, platform speeds, and character config parameters across all Game 1 levels!
    - **Behavioral breakage**: Dynamic rigid bodies bounce off stairs, resist abrupt stops, and behave unpredictably on steep slopes/platforms; switching mid-production invalidates all level traversal tuning.
  - **Containment seam (if any)**: Keep `CharacterController` API phrased in terms of `desired_velocity` / `impulse` / `GroundedInfo` rather than exposing raw force vs sweep internals.
  - **Tentative pick**: Option A (kinematic swept virtual controller — ideal for crisp stylized third-person platforming/exploration like Wind Waker).

- **Implementation placement relative to Jolt (`physics` extension vs `physics` sweep primitives)**
  - **Question**: Since `physics` hides `JPH::*` behind `ADR-003`, does `character_controller` implement its own sweep-and-slide loop using `physics::shape_cast` / `overlap_shape` queries, or delegate to a thin `physics`-owned `VirtualCharacter` wrapper over `JPH::CharacterVirtual`?
  - **Candidate options**:
    - Option A: Implement the high-level controller logic in `character_controller` using `physics`'s public `shape_cast` + `overlap_shape` + `add_impulse` API (making `character_controller` 100% engine-owned, easily customizable for ledges/slopes, and testable against `NullPhysics`!).
    - Option B: Wrap `JPH::CharacterVirtual` inside `physics` and make `character_controller` a thin gameplay tuning wrapper.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `physics` public API surface (`shape_cast` / penetration depth queries), `character_controller`, `ecs` sync order.
    - **Affected artifacts / data**: Reflected `CharacterConfig` fields and subtle step-up/slope edge behavior.
    - **Behavioral breakage**: Jolt's `CharacterVirtual` has specific assumptions (e.g. `ExtendedUpdate` staircase heuristics and `CharacterContactListener`) that differ from a custom sweep loop; swapping engines/solvers later changes movement edge cases across levels.
  - **Containment seam (if any)**: Test both in a Phase 6 spike; expose a single engine-owned `CharacterMotor` config/state contract in `character_controller` regardless of whether Jolt's `CharacterVirtual` or engine sweep loop runs underneath.
  - **Tentative pick**: Prototype spike in Phase 6: prefer Option A if `physics` sweep/penetration queries perform within budget on WASM (better modularity & `NullPhysics` testability), else wrap `JPH::CharacterVirtual` cleanly inside `physics` behind `character_controller`'s engine API.

- **Control input & authority boundary (`MoveCommand` vs `ecs` / `input` coupling)**
  - **Question**: Does `character_controller` read `input` actions directly, or consume an explicit `CharacterInput` / `MoveCommand` struct written by player controls or AI?
  - **Candidate options**:
    - Option A: Consume a pure data `CharacterCommand` (`desired_velocity_xz`, `facing_dir`, `jump_pressed`, `sprint`, optional `external_impulse`) populated by `game_framework` (from `input` for player, or AI behavior for NPCs).
    - Option B: `character_controller` binds directly to `input` actions and `third_person_camera` yaw.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `input`, `game_framework`, `third_person_camera`, `ecs`, unit tests.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Coupling to `input` prevents AI NPCs, cutscenes, and headless deterministic movement tests from reusing `character_controller`!
  - **Containment seam (if any)**: Strictly keep `input` and camera yaw conversion in `game_framework` / gameplay controller, feeding pure world-space intent into `character_controller`.
  - **Tentative pick**: Option A (pure world-space `CharacterCommand` input decoupled from `input` and `third_person_camera`).
