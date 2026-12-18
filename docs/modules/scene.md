# Module: scene

Max 120 lines (docs/README.md). Contract only.

## Requirements (from the human)
- Every entity whose transform changes in a fixed step is interpolated, not only physics bodies. (confirmed)
- A teleport (respawn, level load, editor drag) shows the new transform at once, without blending. It writes both states, no flag latch. (confirmed)
- Blending is done in local space. World transforms are composed from the parent chain every frame. (confirmed)
- Interpolated transforms are SoA by field (origin, basis) now. SIMD comes after the first game. (confirmed 2026-12-19)
- Static entities (previous equals current) skip blending. (confirmed)
- Two clock bindings: Simulation (simulation_clock(), stops on pause) and Presentation (presentation_clock(), keeps running). (confirmed)
- Part setters for position, quaternion, Euler rotation in radians, Euler rotation in degrees, and scale; world_transform for gameplay. Names follow Godot (rotation in radians, rotation_degrees in degrees). (confirmed 2026-12-19; degrees added 2026-12-20)
- Node is a thin wrapper over a World and an entt::entity. It lives in this module, adds methods, owns no data, and is made where used. (confirmed 2026-12-19)
- Node checks its entity in debug builds only. In release, using a Node on a dead entity is undefined behavior. (confirmed 2026-12-19)

## Purpose
Render state of transforms: previous and current local transform of each entity, stored as SoA fields, blending between fixed steps, teleport, world transforms for gameplay and rendering, and the Node wrapper over them.
NOT the Transform type and its math (math). NOT hierarchy, names and entity lifetime (ecs). NOT the clocks (clock) or the fixed schedule (eventloop). NOT scene files (scene_loader). NOT culling or draw lists (render_extract).

## Public API
- Components in the entt registry of an ecs World, plain structs in arf::scene. Interpolated state: `OriginPrev`, `OriginCurr` (vector3<float>), `BasisPrev`, `BasisCurr` (basis<float>), `ClockBinding` (enum: Simulation, Presentation). Output: `RenderTransform` (transform3d<float>, written by scene only).
- Free functions: `track`, `set_transform`, `teleport`, `current`, `world_transform`, `begin_fixed_step`, `frame_update`, `register_scene`.
- Parts: `position`, `set_position`, `scale`, `set_scale`; `quaternion` and `set_quaternion`; `rotation(world, e, order)` and `set_rotation(world, e, euler, order)` in radians; `rotation_degrees(world, e, order)` and `set_rotation_degrees(world, e, euler_degrees, order)` in degrees. Order defaults to EulerOrder::Yxz. Setters and getters that take angles or values of any scalar are templates over T (float or double); they convert to float before storing.
- `arf::scene::Node`: built from `World&` and `Entity`. Access: `entity()`, `world()`, `registry()`. Transform: `position`, `set_position`, `quaternion`, `set_quaternion`, `rotation`, `set_rotation`, `rotation_degrees`, `set_rotation_degrees`, `scale`, `set_scale`, `transform`, `set_transform`, `teleport`, `world_transform`, `render_transform`. Name and hierarchy: `name`, `set_name`, `parent` (optional Node, empty for a root), `children`, `attach`, `reparent`, `move_child`, `destroy`. Transform methods forward to the free functions; name and hierarchy forward to ecs.

## Consumer summary
- Call `track` once for each moving entity (B1). Entities that never move still get a RenderTransform (B7).
- Gameplay writes with `set_transform` or a part setter, and reads `current` or `world_transform` (B13, B14).
- Angles: radians by default (`rotation`), degrees on request (`rotation_degrees`). Both store the same value (B15).
- A jump must use `teleport`; a change outside a fixed step is blended (B4, B11).
- RenderTransform is valid after `frame_update`. Read it, do not write it.
- Build `Node{world, entity}` where it is used. Do not store it in components, across frames, or across `co_await`; build it again after an await (B17).
- Store `entt::entity` and `World&` for a reference that lives on. The World must outlive every Node and every coroutine holding its `World&` (B18).
- `attach`, `reparent`, `destroy`, `move_child` and `set_name` take effect at flush (B19). Set up an entity before `attach`.
- Loop thread only (Threading model).

## Threading model
Loop thread only, as ecs. Nothing here is thread safe. The module creates no threads (constraints.md).

## Behavior rules
- B1: `track` on an entity that already has OriginCurr fails the check (ARF_CHECK_IN, group SCENE), keeps the state and returns false. Otherwise it sets previous, current and RenderTransform to the transform and returns true.
- B2: `set_transform`, the part setters and `teleport` on an entity without OriginCurr return false and log nothing. `current` returns empty.
- B3: `begin_fixed_step(world, binding)` copies current fields into previous fields for tracked entities with that binding only.
- B4: `teleport` writes previous and current fields together. Every later `frame_update` shows the new transform for every alpha, until `set_transform` changes the current state.
- B5: `frame_update` blends an entity whose previous fields differ from its current: origin by math lerp; basis by converting both to rotation quaternion and scale, slerping the rotation, lerping the scale, rebuilding the basis. Equal fields give the current value unchanged (DR2).
- B6: A Presentation entity uses `alpha(presentation_clock())`; a Simulation entity uses `alpha(simulation_clock())`.
- B7: `frame_update` writes RenderTransform for every attached entity, parents first. A root's RenderTransform is its local transform; a child's is the parent's times its own local transform. No OriginCurr counts as identity.
- B8: Scene takes alpha from eventloop as is (eventloop B16); it computes none.
- B9: Destroying an entity removes its scene components through entt. The module keeps no list.
- B10: Two Worlds share no scene state.
- B11: Writes outside a fixed step are blended from previous, so a visible jump needs `teleport`.
- B12: While a simulation clock is stopped, its alpha is constant (eventloop B26), so its entities keep their blended transform.
- B13: `set_position`, `set_quaternion`, `set_rotation`, `set_rotation_degrees` and `set_scale` change only their part; the other parts keep their values.
- B14: `world_transform` composes the current local transforms root down to the entity (math B7). It does not read RenderTransform.
- B15: For the same angles and order, `set_rotation` (radians), `set_rotation_degrees` (degrees, converted to radians with math's degree conversion, verify name in math.md) and `set_quaternion` give the same stored quaternion. `rotation` returns radians and `rotation_degrees` returns degrees, both for the order given, from the stored quaternion.
- B16: A Node built from a dead or null entity fails a check in debug builds (ARF_CHECK_IN, group SCENE_NODE). In release the check is off and any use of such a Node is undefined behavior.
- B17: A Node is not stored in components or kept across a frame, and not kept across `co_await`.
- B18: The World outlives every Node made from it and every coroutine holding its `World&`.
- B19: `attach`, `reparent`, `destroy`, `move_child` and `set_name` on a Node return at once and act at flush (ecs B4).
- B20: Each Node method has the same result as the free function it forwards to, and changes only what that function changes.
- B21: Two Node values over the same entity read and write the same state.

## Design rules
- DR1: Interpolated state is SoA by field: `OriginPrev`, `OriginCurr`, `BasisPrev`, `BasisCurr` are separate dense entt pools. Scene never stores a Transform3D or a TRS (quaternion, scale) in its components (ADR-023).
- DR2: Equality for skipping the blend compares stored values exactly, with no tolerance.
- DR3: Storage is float. Templates accept float or double and convert to float before storing. No double storage.
- DR4: `frame_update` visits entities through ecs queries (scene instance, Parent, Children), parents first (ecs B5). Scene writes no hierarchy data.
- DR5: Free functions and Node are in arf::scene (ADR-006). Check groups SCENE and SCENE_NODE are declared with `arf_check_group` (ADR-022).
- DR6: No global state (ADR-007). All scene data lives in the World.
- DR7: No SIMD intrinsics and no Highway headers. SIMD changes the loops over DR1 arrays, not the layout.
- DR8: Components are plain structs, not registered in entt::meta. Scene creates and destroys no entities.
- DR9: `register_scene` is the only place that attaches scene to eventloop. The Presentation clock gets its own fixed schedule, because eventloop alpha needs one on every clock it reads.
- DR10: File layout. `scene.h` and `scene.cpp`: free functions, components. `scene.hpp`: template overloads of the free functions, which convert and forward to `scene.cpp`. `node.h`: class Node declaration, with its template members declared. `node.hpp`: template member definitions. `node.cpp`: non-template members. No class is defined only inside a .cpp.
- DR11: Node holds `World&` and `Entity` only. It caches no value.
- DR12: Bodies of non-template functions are never on one line (conventions). Degree functions store no angles; they only convert.

## Test strategy
- doctest, tests/scene_test.cpp (ADR-010). Headless: ecs World, math and FakeLoop (tests/eventloop_fake.h). No GPU, no window.
- Blending tests use explicit FakeLoop turns with explicit dt; no clock is read.
- Cover B1 to B15 and B17 to B21. B7: a rotating parent moves its child, compared with math's composition. B14: `world_transform` equals `frame_update` composition at alpha 1.
- B4: teleport, then several frame_updates with no fixed step.
- B3, B6: after a Simulation step only Simulation entities copy previous; two bindings get different alphas in one turn.
- B5: a 90-degree turn blended at alpha 0.5 gives 45 degrees, unit columns, scale kept.
- B13, B15: part setters; the three rotation inputs (radians, degrees, quaternion) with the same angles give the same stored value; float and double inputs.
- B16 in debug builds only: RecordBuffer receives the check message. No test checks the release behavior (undefined by design).
- Compare with math's tolerance.

## Decisions
- Global: ADR-006, ADR-007, ADR-009, ADR-012, ADR-020, ADR-021, ADR-022, ADR-023.
- Module decisions (no ADR): depends on ecs, clock and eventloop; local-space blending; teleport writes both states; two clock bindings with a fixed schedule each; SoA by field now, SIMD later; Node lives in this module in its own files (DR10); B16 is a debug-only check, release is undefined behavior (ADR-022 group off in release); degree functions are conversions on top of radian functions (ADR-021 kept).
- Open: none blocks the rules.

