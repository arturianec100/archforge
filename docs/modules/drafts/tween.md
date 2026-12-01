# Module Draft: tween

Exploratory pre-contract draft (precedes `docs/modules/tween.md`).

- **Identity & placement**
  - **Proposed name**: `tween` (alternatives: `interpolation`, `easing`, `timelines`)
  - **Roadmap phase(s)**: `P7`
  - **Scope**: Generic property interpolation over any reflected field or typed target (UI layouts, transforms, material floats/colors, scalar values), rich easing curves, and composable sequential/parallel timeline sequences driven by `clock` (`Clock&`) and `eventloop`.
  - **Non-goals / boundaries**:
    - NOT `rigging` (does not sample skeletal bone clips or blend character poses)
    - NOT `math` (consumes `math` vector/quaternion `lerp`/`nlerp` helpers; owns time-based curve evaluation and scheduling)
    - NOT `scene` (does not manage fixed-step `prev`/`curr` render interpolation)
  - **Likely dependencies**: `common`, `math`, `clock`, `logging`, `eventloop`, `reflection`, optional `ecs` (safe entity-bound tweens)
  - **Likely consumers**: `ui_rml`, `game_framework`, `third_person_camera`, `loading_screen`, `renderer` (material anims), `audio` (volume fades)

## 1. Typical features (baseline in popular game engines)
- **Typed & reflection-driven value tweens**
  - Interpolate `float`, `double`, `int` (rounded), `vec2`, `vec3`, `vec4`, `Color`, `quat` (`nlerp`/`slerp`), either via direct lambda/typed accessor or `reflection::PropertyPath` on an entity/object
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 7: generic tweening of any reflected property)
    - **Web / headless note**: Pure CPU scheduler driven by `clock` + `eventloop` (`FakeLoop` deterministic tests in `doctest`).
- **Standard easing library & custom curves**
  - Linear, Quad/Cubic/Quart/Quint/Sine/Expo/Circ/Back/Elastic/Bounce (`In`, `Out`, `InOut`), Smoothstep, Step, and sampled Cubic Bezier / Hermite animation curves
    - **Game 1 relevance**: `required` (juicy UI transitions, chest popups, screen fades, camera shakes)
    - **Web / headless note**: Pure stateless math functions; zero overhead.
- **Composable sequences (`Sequence` / `Parallel` / `Delay` / `Callback` / loops)**
  - Chain delays, parallel tween groups, ping-pong/repeat counts, completion callbacks, and `eventloop::Task<void>` awaitable `await_tween(handle)` integration!
    - **Game 1 relevance**: `required` (scripted gameplay sequences in Phase 11 alongside coroutines)
    - **Web / headless note**: Destroying a `Task` awaiting a tween cleanly cancels or detaches without leaks (`eventloop` B8/B9).
- **Explicit `Clock&` binding & safe lifetime cancellation**
  - Gameplay tweens run on `simulation_clock()` (stopping cleanly on pause), while UI/menu tweens run on `presentation_clock()`; handles (`Handle<TweenTag>`) support `cancel()`, `pause()`, `complete_immediately()`
    - **Game 1 relevance**: `required` (matches `clock.md` and `eventloop.md`)
    - **Web / headless note**: Tested against `clock` pause mask bits in `doctest`.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Spring / second-order dynamics evaluator (`SpringTween` / `DampedSpring`)**
  - **What it is**: Target-chasing continuous spring physics (`frequency`, `damping_ratio`, `initial_velocity`) where target values can change mid-flight without snapping velocity to zero like fixed-duration easings do.
  - **Where seen**: SwiftUI/React Spring, Unity DOTween/Feel spring extensions, Godot custom spring plugins.
  - **Value vs cost for archforge**: Incredible polish for stylized UI popups, floating markers, and camera FOV kicks with ~25 lines of closed-form/semi-implicit math!
  - **Status**: `prototype spike`
- **Scrubbable deterministic timeline track asset (`TimelineAsset`)**
  - **What it is**: Serialized multi-track keyframe curves (material glow + sound cue + transform move) evaluable forward, backward, or scrubbed at arbitrary `t` in the editor.
  - **Where seen**: Unity Timeline, Unreal Sequencer, Godot `AnimationPlayer` property tracks.
  - **Value vs cost for archforge**: Nice for Phase 11 cutscenes if kept lightweight over `serialization`, though code-composed `Sequence` + coroutines cover most Game 1 needs first.
  - **Status**: `defer (keep seam)` (keep curves/tracks evaluable at arbitrary normalized `t in [0, 1]`)

## 3. Unseen features (absent from popular engines, meaningful here)
- **Coroutine-native `co_await tween(...)` with automatic RAII cancel-on-destroy**
  - **Concept**: Because `eventloop` already provides lazy `Task<T>` where destroying a suspended `Task` destroys its locals and cancels its awaiter (`eventloop` B8/B9), `co_await tween::to(...)` naturally cancels the tween if the owning gameplay object/UI component closes mid-animation—no manual `on_destroy` tween cleanup boilerplate!
  - **Why meaningful in this module**: Eliminates the #1 crash bug in C++/Unity tween libraries (dangling `this` pointers inside tween callbacks after an entity or UI dialog is destroyed).
  - **Prerequisite / seam needed**: `eventloop::Task` awaiter interface bound to `Clock&`.
  - **Feasibility**: `cheap experiment`
- **Reflection-validated target liveness guards (no raw member pointers)**
  - **Concept**: Fire-and-forget tweens targeting an `ecs::Entity` or reflected `Handle` validate liveness via `World::alive(entity)` / `Handle` generation before every property write, auto-cancelling cleanly instead of crashing or corrupting freed memory if the target vanished.
  - **Why meaningful in this module**: Enforces ADR-009 ("never crash") even for fire-and-forget `tween::play(...)` calls not wrapped in a coroutine.
  - **Prerequisite / seam needed**: `ecs` `Entity` handle check or explicit `AliveToken` predicate.
  - **Feasibility**: `cheap experiment`
- **Conflict-detection & policy (`Overwrite` / `KillPrevious` / `Skip`) on duplicate targets**
  - **Concept**: Optional target-key tracking (`(target_id, property_hash)`) so starting a new fade-out tween on a button automatically cancels any active fade-in tween fighting over the exact same property instead of causing oscillating glitches!
  - **Why meaningful in this module**: Solves hover-in/hover-out UI flicker and repeated damage-flash bugs automatically with one explicit flag.
  - **Prerequisite / seam needed**: Target + `PropertyPath` hash key in active tween table.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Target binding & memory-safety contract (`AliveToken` / `Entity` / `PropertyPath` vs raw pointers)**
  - **Question**: How do tweens reference the object/field they mutate over multiple future frames without risking use-after-free?
  - **Candidate options**:
    - Option A: Every tween is either (1) bound to an explicit liveness predicate / `Entity` handle / `Handle<Tag>` + `PropertyPath` (or typed setter), auto-cancelling when dead, OR (2) owned as an RAII `TweenAwaiter` / `ScopedTween` handle that cancels on destruction (`eventloop` B9). Raw unguarded `float*` targets are disallowed in public APIs.
    - Option B: Allow raw `T*` pointers everywhere (like classic C tweeners).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ui_rml`, `game_framework`, `third_person_camera`, `loading_screen`, `audio`.
    - **Affected artifacts / data**: None on disk, but every call site signature and coroutine ownership pattern changes!
    - **Behavioral breakage**: Raw `T*` pointers cause silent memory corruption in WASM/desktop whenever an entity is destroyed or a UI widget re-renders mid-tween.
  - **Containment seam (if any)**: Make `ScopedTween` / `co_await` handle the safe ownership default, and require `Entity` / `LivenessCheck` for detached `spawn_tween` calls.
  - **Tentative pick**: Option A (RAII `ScopedTween` / `Task` awaiter + `Entity`/token-guarded detached tweens; no raw unguarded `T*`).

- **Completion timing & zero-duration / frame-of-creation semantics**
  - **Question**: When a tween is created with `duration = 0`, or finishes mid-frame on a large `dt`, does it evaluate at `t = 1` on the same turn or next turn, and how do chained sequence steps handle overshoot `dt`?
  - **Candidate options**:
    - Option A: Carry overshoot time (`rem_dt`) forward into the next `Sequence` step within the same tick so multi-step sequences never drift/stretch total duration across variable framerates! Always apply `t = 1.0` exact endpoint value before firing `on_complete`.
    - Option B: Clamp each step to finish on a turn boundary and discard leftover `dt` (causes sequences to run slower at 30 fps than 60 fps!).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `game_framework` (timed cutscenes/doors/traps), `ui_rml`, `audio` fades, `doctest` timing tests.
    - **Affected artifacts / data**: Authored timeline timings and animation sync points.
    - **Behavioral breakage**: Discarding leftover `dt` makes scripted sequences go out of sync with `audio` music/dialogue or `clock` timers on mobile browsers running at 30 fps!
  - **Containment seam (if any)**: Keep `Sequence` timing cumulative from `clock::now()` / carried remainder inside `tween`'s evaluator from day one.
  - **Tentative pick**: Option A (overshoot remainder carry across `Sequence` steps + guaranteed exact `t = 1.0` evaluation before completion callback).

- **Reflected property mutation hook vs direct memory write (`reflection` setter contract)**
  - **Question**: When a reflection-driven tween animates a field (e.g., `Transform::position` or `Material::opacity`), does it mutate through `reflection` setter/on-change hooks so dirty flags fire automatically, or write raw bytes?
  - **Candidate options**:
    - Option A: Write through `reflection::FieldDesc` / typed setter callback (or `observables` setter) so dependent dirty flags (`renderer` material UBO upload, `scene` transform update, `ui_rml` style dirty) trigger cleanly.
    - Option B: Raw `memcpy` into struct offset.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `reflection`, `renderer`, `ui_rml`, `observables`, `scene`.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Raw writes fail to invalidate cached GPU uniforms, `observables` subscribers, or RmlUI DOM styles, making tweens appear frozen!
  - **Containment seam (if any)**: Tween exclusively through `reflection::FieldDesc::set` or explicit typed `Setter` lambdas.
  - **Tentative pick**: Option A (setter-based / `reflection` accessor mutation preserving invariant & dirty notifications).
