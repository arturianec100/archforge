# Module Draft: game_framework

Exploratory pre-contract draft (precedes `docs/modules/game_framework.md`).

- **Identity & placement**
  - **Proposed name**: `game_framework` (alternatives: `behaviors`, `gameplay`, `actors`)
  - **Roadmap phase(s)**: `P11`
  - **Scope**: Thin, ergonomic C++ gameplay micro-framework layered on top of `ecs` and `eventloop` coroutines: entity behavior/controller lifecycle hooks, coroutine-backed scripted event sequences, triggers and interactables, pickups, dialogue/message hooks, and checkpoint management.
  - **Non-goals / boundaries**:
    - NOT `physics` or `character_controller` (consumes trigger events and drives `CharacterCommand`; does not implement collision solvers)
    - NOT `ecs` (builds ergonomic facades/hooks over `ecs::World` and `EntityRef`; does not own component storage)
    - NOT `savegame` (fires checkpoint events and fills reflected progression state; does not write JSON/CBOR to `user://`)
    - NOT `ui_rml` (emits dialogue/prompt state to `observables`/UI hooks without hardcoding UI layouts)
  - **Likely dependencies**: `common`, `math`, `clock`, `logging`, `eventloop`, `input`, `ecs`, `scene`, `physics`, `character_controller`, `audio`, `rigging`, `tween`, `third_person_camera`, `savegame`, `observables`
  - **Likely consumers**: Game 1 gameplay modules, future games, and future LLM-written mods (`README.md`)

## 1. Typical features (baseline in popular game engines)
- **Entity behavior lifecycle & entity-bound coroutine tasks**
  - Clean `on_start`, `on_update(dt)`, `on_fixed()`, `on_destroy` hooks plus `spawn_for_entity(entity, Task<void>)` that automatically cancels/destroys the coroutine if that `ecs::Entity` dies or the scene unloads
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 11)
    - **Web / headless note**: Works deterministically under `eventloop::FakeLoop` + `NullPhysics` + `NullRenderer` in headless `doctest`!
- **Triggers, proximity interactables & focus prioritization**
  - Area triggers (`Enter`/`Exit` once/repeatable filters), player interactable detection (closest / camera-facing weighted interact target), prompt hook (`"Open Chest"`), and activation callback
    - **Game 1 relevance**: `required` (Phase 11 exit: exploration prototype with interactions)
    - **Web / headless note**: Decoupled from concrete HUD rendering via `observables` / events so headless tests verify interaction selection without UI!
- **Pickups, checkpoints & scripted sequence helpers**
  - Collectible pickups with tween/audio hooks, respawn checkpoint activation (storing respawn `Transform` + `scene::teleport` on restore), and sequential coroutine helpers (`wait_until`, `play_tween`, `move_to`, `play_dialogue`)
    - **Game 1 relevance**: `required` (Phase 11 & 13 vertical slice)
    - **Web / headless note**: Scripted sequences advance strictly on `simulation_clock()` so pausing stops cutscenes cleanly!
- **Dialogue / notification message bus**
  - Lightweight event/async coroutine interface (`show_message(speaker, text_id)` -> awaits player advance/dismissal or timed toast) decoupled from UI styling
    - **Game 1 relevance**: `required`
    - **Web / headless note**: Headless test fake auto-confirms prompts to exercise multi-line quests in CI!

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Desktop C++ gameplay hot-reload (shared-library / script state preservation)**
  - **What it is**: Compiling Game 1's gameplay behavior module as a reloadable `.so` on Linux dev builds, serializing reflected behavior state before unload and restoring it after reload without restarting the editor/scene.
  - **Where seen**: Unreal Live Coding / Hot Reload, Mach/The Machinery plugin reload.
  - **Value vs cost for archforge**: `_GLOBAL_ROADMAP.md` Phase 11 notes "Hot-reload-friendly structure where feasible on desktop"—designing behaviors around plain reflected `ecs` data + stateless behavior callbacks keeps the `.so` reload door open cleanly without paying complexity in Game 1!
  - **Status**: `defer (keep seam)`
- **Gameplay Ability / Tag-based condition & cooldown system**
  - **What it is**: Hierarchical gameplay tags (`State.Swimming`, `Ability.Dash`, `BlockedBy.Cutscene`) with automatic tag-requirement gating and cooldown timers.
  - **Where seen**: Unreal Gameplay Ability System (GAS), Godot tag-state plugins.
  - **Value vs cost for archforge**: Great structure once games have multiple abilities/status effects; for Game 1 exploration, lightweight `hashed_string` tag sets + `clock` cooldown timestamps give 80% of the benefit cleanly.
  - **Status**: `prototype spike`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Entity-scoped `Task` lifetime tree (zero dangling `this` across entity destruction)**
  - **Concept**: Every gameplay coroutine spawned on an entity is owned by an `EntityTasks` component inside `ecs`. The moment `World::destroy(entity)` runs (or a scene unloads), `ecs` destroys that entity's `Task` frames cleanly (`eventloop` B8), running local destructors and automatically cancelling active `delay()`, `tween`, and dialogue waits—zero boilerplate `if (!alive)` checks inside every `co_await`!
  - **Why meaningful in this module**: C++20 coroutines in games are notorious for dangling pointers when entities die mid-script; tying `Task` ownership directly to `ecs` entity lifetime makes coroutine gameplay rock-solid and leak-free!
  - **Prerequisite / seam needed**: `ecs` component destructor hook + `eventloop::Task` cancellation (`B8`).
  - **Feasibility**: `cheap experiment`
- **Deterministic headless playthrough simulator (`ScenarioRunner`)**
  - **Concept**: Scripts virtual `CharacterCommand` + `Interact` inputs over `eventloop::FakeLoop` + headless `PhysicsWorld` + `game_framework` in `doctest` (e.g., walk to chest -> press interact -> verify item in `savegame` -> trigger checkpoint -> respawn), proving entire gameplay loops in seconds in CI!
  - **Why meaningful in this module**: Enables automated end-to-end gameplay regression testing (and generates Phase 12 asset-load traces!) without manual browser clicking.
  - **Prerequisite / seam needed**: Decoupled `CharacterCommand` / `Interact` intents + `FakeLoop`.
  - **Feasibility**: `cheap experiment`
- **Mod-ready header + reflected component behavior contract**
  - **Concept**: Exposes all gameplay primitives (`Trigger`, `Interactable`, `Pickup`, `Checkpoint`, `Sequence`) as clean reflected components and small free-function/facade APIs documented directly for LLM consumption (`README.md` planned modding goal).
  - **Why meaningful in this module**: Makes Game 1's gameplay layer directly validate `archforge`'s long-term vision of LLM-authored mods.
  - **Prerequisite / seam needed**: `reflection` metadata + clean `ecs` `EntityRef` facade.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Behavior programming model (ECS data + stateless system/coroutine functions vs OO `Actor`/`MonoBehaviour` inheritance)**
  - **Question**: How do gameplay authors write custom behaviors (`Chest`, `EnemyPatrol`, `MovingBridge`, `NPC`)?
  - **Candidate options**:
    - Option A: Reflected POD/struct components on `ecs` entities + registered typed behavior hooks / entity-scoped `Task<void>` coroutine functions (plus an optional lightweight `EntityFacade` helper wrapping `World&` + `Entity` for ergonomic gameplay code!). No C++ inheritance hierarchy of `GameObject`s or `virtual void tick()` on entities.
    - Option B: Classic OOP `class Chest : public Actor` owning raw pointers and virtual update methods.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ecs`, `scene_loader`, `savegame`, `editor_panels` (inspector), `editor_state` (PIE clone & undo!), and every gameplay script in Game 1!
    - **Affected artifacts / data**: Every scene/prefab schema and savegame persistence layout.
    - **Behavioral breakage**: OOP inheritance breaks `ecs` World snapshots, complicates reflection/serialization, and blocks desktop `.so` hot-reload (`_GLOBAL_ROADMAP.md` Phase 11) and future multi-threaded ECS updates (§5)!
  - **Containment seam (if any)**: Provide an ergonomic non-owning `EntityFacade` (`ActorView`) value wrapper over `(World&, Entity)` so gameplay scripts still read cleanly (`hero.position()`, `hero.spawn_task(...)`) while keeping all state in reflected `ecs` components.
  - **Tentative pick**: Option A (reflected `ecs` components + entity-bound `Task` coroutines + ergonomic `EntityFacade` view).

- **Entity-bound coroutine cancellation & dangling-reference guarantee**
  - **Question**: What happens to running `game_framework` `Task<void>` coroutines (cutscenes, patrolling AI, door animations) when their target entity is destroyed or a level unloads?
  - **Candidate options**:
    - Option A: Store entity-bound `Task` handles inside an `ecs` component (or `World`-scoped task bucket keyed by `Entity`) that automatically cancels/destroys owned tasks on entity destruction/scene unload (`eventloop` B8), AND forbid storing raw `Component*` references across `co_await` suspension points (pass `World&` + `Entity` handle and re-fetch via `alive()`!).
    - Option B: Global detached `eventloop::spawn()` tasks manually checking `if (!alive)` everywhere.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: Every scripted sequence, NPC AI, trigger, and dialogue flow in Game 1.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Detached tasks leak background sequences across level reloads and trigger use-after-free crashes when awaiting tweens/delays on destroyed entities!
  - **Containment seam (if any)**: Expose `spawn_entity_task(World&, Entity, Task<void>)` as the primary gameplay coroutine launcher; reserve `eventloop::spawn` only for app-lifetime managers.
  - **Tentative pick**: Option A (entity-owned `Task` lifetime + handle-only across `co_await` rule).

- **Player input -> action -> gameplay intent layering**
  - **Question**: Do gameplay behaviors (`Interactable`, `PlayerController`, `Dialogue`) read raw keys from `input`, or subscribe to abstract semantic `input` actions / `GameplayCommand` intents?
  - **Candidate options**:
    - Option A: Route raw devices through `input` action mappings (`"move"`, `"jump"`, `"interact"`, `"pause"`) and feed pure intent structs (`CharacterCommand`, `CameraCommand`, `InteractRequest`) into gameplay subsystems, gated by focus state (`GamePlay` vs `UI/Dialogue` vs `Cutscene`).
    - Option B: Poll `input::is_key_down(Key::E)` directly inside `Interactable` / `Player` behaviors.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `input`, `character_controller`, `third_person_camera`, `ui_rml`, `browser_games_portal` (mobile touch virtual buttons!), automated headless tests.
    - **Affected artifacts / data**: Rebindable control configs and mobile touch layout mappings (`docs/constraints.md` / P12).
    - **Behavioral breakage**: Hardcoded keyboard polling breaks touch controls on mobile browsers, gamepads, and input-context locking during dialogue/pause menus!
  - **Containment seam (if any)**: Maintain an explicit `InputContextStack` (`Gameplay` / `Dialogue` / `Menu` / `Cutscene`) feeding mapped action intents into `game_framework`.
  - **Tentative pick**: Option A (semantic `input` actions + input-context gating + intent structs).
