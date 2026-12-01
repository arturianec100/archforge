# Module Draft: physics

Exploratory pre-contract draft (precedes `docs/modules/physics.md`).

- **Identity & placement**
  - **Proposed name**: `physics` (alternatives: `jolt_physics`, `dynamics`, `collision`)
  - **Roadmap phase(s)**: `P6`
  - **Scope**: Jolt Physics integration in `eventloop`'s fixed-timestep loop (with a `NullPhysics` headless backend): rigid bodies (`Static`, `Kinematic`, `Dynamic`), primitive/convex/cooked-mesh shapes, collision layers/filters, joints/constraints, forces/impulses/velocities, scene queries (raycasts, shape casts, overlaps), trigger/contact event delivery, physics components synced with `ecs`/`scene`, and physics debug draw via `gizmo`.
  - **Non-goals / boundaries**:
    - NOT `character_controller` (does not implement third-person slope/step/ground locomotion logic; exposes sweep/overlap queries and body APIs that `character_controller` builds on)
    - NOT `resource_formats` (consumes decoded cooked mesh/convex shapes; does not define on-disk binary formats)
    - NOT `third_person_camera` (does not implement camera spring-arm collision avoidance)
  - **Likely dependencies**: `common`, `math`, `clock`, `logging`, `eventloop`, `reflection`, `resource_loader`, `resource_formats`, `ecs`, `scene`, optional `gizmo`, `JoltPhysics` (private inside `.cpp`)
  - **Likely consumers**: `character_controller`, `third_person_camera`, `game_framework`, `scene_loader`, `editor_panels`, `editor_viewport`

## 1. Typical features (baseline in popular game engines)
- **Instantiable `PhysicsWorld` & rigid body lifecycle**
  - Non-global `PhysicsWorld` (`ADR-007`) stepped on `eventloop::on_fixed`, supporting `Static`, `Kinematic`, and `Dynamic` bodies with mass, friction, restitution, damping, gravity scale, and sleep thresholds
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 6 exit playground)
    - **Web / headless note**: Must run single-threaded on `wasm32` (`JPH::JobSystemSingleThreaded` or equivalent) and compile cleanly with `-fno-exceptions`; `NullPhysics` backend supports headless unit testing without Jolt initialization when desired, while Jolt itself also runs headlessly without GPU/window!
- **Shapes, cooked collision meshes & joints/constraints**
  - Primitives (`Box`, `Sphere`, `Capsule`, `Cylinder`), `ConvexHull`, `TriangleMesh` (from `resource_formats`), compound shapes, and joints (`Fixed`, `Hinge`, `Point`, `Distance`, `Slider`)
    - **Game 1 relevance**: `required` (Phase 6 exit: stacked bodies & jointed objects)
    - **Web / headless note**: Watch WASM binary size of unused Jolt features (disable debug renderer/unused broadphase layers or double-precision Jolt in release builds).
- **Forces, impulses, velocities & scene queries**
  - `add_force`, `add_impulse`, `set_linear_velocity`, `raycast`, `raycast_all`, `shape_cast`, `overlap_sphere` / `overlap_box` with layer bitmasks
    - **Game 1 relevance**: `required` (interactables, ground checks, camera collision, projectiles)
    - **Web / headless note**: Queries execute deterministically on loop thread.
- **Contact/trigger events & `gizmo` debug visualization**
  - `TriggerEnter`/`Stay`/`Exit` and `ContactBegin`/`End` events emitted to `ecs` / callers; collider wireframes, contact normals, and constraints drawn via `gizmo`
    - **Game 1 relevance**: `required` (Phase 6 & 11 triggers/checkpoints)
    - **Web / headless note**: Debug draw records into `gizmo` (`FixedStep` scope) and strips cleanly in release WASM.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Deterministic cross-platform physics snapshot & rollback (`PhysicsSnapshot`)**
  - **What it is**: Capturing Jolt's `StateRecorder` binary state per fixed tick to rewind and re-simulate frames deterministically.
  - **Where seen**: Competitive fighting/racing networking plugins, Jolt determinism samples.
  - **Value vs cost for archforge**: Valuable future seam for editor deterministic replay or future server reconciliation (§5), though unused in singleplayer Game 1.
  - **Status**: `defer (keep seam)`
- **Continuous Collision Detection (CCD) linear cast per fast body + buoyancy volume helpers**
  - **What it is**: Opt-in `MotionQuality::LinearCast` for fast projectiles/thrown props plus simplified water buoyancy force volumes matching `renderer` water plane height.
  - **Where seen**: Unreal/Unity water physics plugins (Crest/NWH Buoyancy).
  - **Value vs cost for archforge**: Game 1 features a stylized water plane (Phase 8); simple analytical buoyancy query on `PhysicsWorld` or `game_framework` fits stylized worlds nicely!
  - **Status**: `prototype spike`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Seamless `scene` interpolation + `teleport` sync contract inside `PhysicsWorld::sync_transforms`**
  - **Concept**: Explicit pre-step (`ecs` kinematic/teleported entities -> Jolt bodies + `scene::begin_fixed_step`) and post-step (`Jolt active bodies -> scene::set_fixed_transform`) synchronization so dynamic bodies automatically get smooth `alpha(simulation_clock())` rendering and instant `teleport()` snap handling with zero manual glue code in gameplay.
  - **Why meaningful in this module**: Eliminates the classic Unity/Godot newbie trap where rigid bodies stutter at non-60Hz refresh rates or drag across the screen after a respawn teleport!
  - **Prerequisite / seam needed**: `scene` fixed-step transform table + `ecs` dirty/teleport tags.
  - **Feasibility**: `cheap experiment`
- **No-Jolt-leakage `doctest` query/trigger harness (`NullPhysics` + real Jolt dual tests)**
  - **Concept**: Public headers expose zero `JPH::*` symbols (`ADR-003`), so higher-level modules (`character_controller`, `third_person_camera`, `game_framework`) can test against a scripted `NullPhysics` mock (returning deterministic fake ray hits/overlaps) in microsecond unit tests, while `physics_test.cpp` tests real Jolt stepping headlessly.
  - **Why meaningful in this module**: Keeps Jolt's massive C++ headers out of dependent module packs (`docs/README.md` 25k token limit) and speeds up incremental compilation (`docs/constraints.md`).
  - **Prerequisite / seam needed**: Clean `PhysicsBackend` / `IPhysicsWorld` interface or `NullPhysics` mode.
  - **Feasibility**: `cheap experiment`
- **Fixed-step overload & collision-island cost telemetry**
  - **Concept**: Reports per-step active body count, broadphase query count, and sub-step time to `telemetry`, triggering a `check`/warning in dev if a poorly cooked trimesh or pileup exceeds mobile frame budgets.
  - **Why meaningful in this module**: On Snapdragon 662 single-threaded WASM, one unoptimized 50k-tri mesh collider can tank FPS invisibly; surfacing per-step physics cost immediately saves debugging hours.
  - **Prerequisite / seam needed**: `clock::monotonic_now()` + `telemetry` counters.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Jolt isolation (`ADR-003` — zero `JPH::*` types in public `physics/*.h` headers)**
  - **Question**: Do `character_controller`, `third_person_camera`, `game_framework`, and `ecs` interact with Jolt through opaque engine handles (`BodyHandle`, `ShapeHandle`, `JointHandle`, `PhysicsWorld&`) or call `JPH::BodyInterface` / `JPH::CharacterVirtual` directly?
  - **Candidate options**:
    - Option A: Complete isolation: `JPH::*` lives strictly in `engine/physics/*.cpp`; public headers define engine handles (`Handle<PhysicsBodyTag>`), reflected collider/body structs, and query results (`RaycastHit` with `math::vec3`, `Entity`, `PhysicsMaterialId`).
    - Option B: Expose `JPH::PhysicsSystem*` and Jolt headers publicly so `character_controller` calls `JPH::CharacterVirtual` directly.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `character_controller`, `third_person_camera`, `game_framework`, `editor_viewport`, `scene_loader`, `CMake` include propagation.
    - **Affected artifacts / data**: Module packs for all downstream gameplay/camera/controller modules blow past the 25k token limit if Jolt headers leak!
    - **Behavioral breakage**: Exposing Jolt types prevents `NullPhysics` headless mocks for `third_person_camera`/`game_framework` and locks `character_controller` to Jolt's memory model/allocator rules.
  - **Containment seam (if any)**: Expose rich engine-wrapped sweep/cast/filter primitives in `physics` (`cast_shape`, `overlap_shape`, `compute_penetration`) OR keep `character_controller` inside a clean physics-side wrapper while exporting an engine-owned `CharacterController` API.
  - **Tentative pick**: Option A (strictly hide all `JPH::*` headers inside `engine/physics/*.cpp`).

- **Collision layer & filter matrix contract**
  - **Question**: How are collision layers and layer-vs-layer filtering masks defined across static world, dynamic props, player character, triggers, and camera rays?
  - **Candidate options**:
    - Option A: Engine-defined fixed-width layer slot indices (`uint16_t` / `CollisionLayer` enum up to 16 or 32 layers) with a project-config layer interaction matrix (`config` / `PhysicsConfig`) plus per-query `LayerMask` bitmasks.
    - Option B: Hardcoded 2 Jolt broadphase layers (`NON_MOVING`, `MOVING`) exposed directly without logical filter masks.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `character_controller`, `third_person_camera`, `game_framework` (triggers ignoring camera rays!), `scene_loader`, `editor_panels` (dropdowns).
    - **Affected artifacts / data**: Every serialized collider component in scenes and prefabs (`layer` ID/name)!
    - **Behavioral breakage**: Changing layer semantics later causes camera rays to collide with invisible trigger boxes or projectiles to hit player hitboxes.
  - **Containment seam (if any)**: Represent collision layers as named/hashed or config-mapped `CollisionLayer` IDs backed by a central bitmask filter table at `PhysicsWorld` creation.
  - **Tentative pick**: Option A (16/32 named/indexed object layers mapped internally to Jolt broadphase layers + explicit query `LayerMask`).

- **Contact & trigger event delivery timing (synchronous Jolt listener vs post-step buffered queue)**
  - **Question**: When two bodies collide or enter a trigger during `JPH::PhysicsSystem::Update`, are user callbacks invoked inside Jolt's step (where mutating bodies or `ecs` is forbidden/dangerous!) or buffered and dispatched after `Update` finishes?
  - **Candidate options**:
    - Option A: Buffer `ContactEvent` / `TriggerEvent` inside Jolt's `ContactListener` (keeping only valid `Entity` handles + contact points/normals) and flush them onto the `ecs` event bus / `physics` queue right after `Update` completes (before `CommandBuffer` flush).
    - Option B: Invoke gameplay callbacks synchronously from inside Jolt's contact callback.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `game_framework`, `ecs`, `audio` (impact sounds), `character_controller`.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Calling `destroy_entity` or `add_impulse` during Jolt's internal step deadlocks Jolt's body locks or causes undefined behavior!
  - **Containment seam (if any)**: Always queue events in `ContactListener` and dispatch them post-step on the loop thread with guaranteed entity liveness checks (`world.alive(e)`).
  - **Tentative pick**: Option A (buffered post-step event dispatch onto loop thread).

- **Kinematic vs dynamic `ecs` transform synchronization direction**
  - **Question**: When an `ecs` entity has both a `Transform` and a `RigidBody`, who is the authority over `Transform` (`physics` for `Dynamic`, `ecs`/`gameplay` for `Kinematic`), and how does `editor_viewport` override it when paused?
  - **Candidate options**:
    - Option A: Explicit `BodyMotionType` contract: `Dynamic` bodies write back to `scene`/`ecs` transforms after each fixed step (unless teleported/edited by `ecs` dirty flag); `Kinematic` bodies read from `ecs`/`scene` into Jolt before each fixed step; `Static` bodies sync only on creation or explicit editor move.
    - Option B: Bidirectional blind copy every tick.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ecs`, `scene`, `character_controller`, `editor_viewport`, `game_framework`, `render_extract`.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Blind bidirectional sync makes moving platforms fail or causes editor gizmo drags to fight physics forces!
  - **Containment seam (if any)**: Clear `PhysicsSync` phase ordering in `ecs` + explicit `teleport_body` API when gameplay or editor overrides a dynamic body.
  - **Tentative pick**: Option A (motion-type-directed sync + explicit `teleport_body` override).
