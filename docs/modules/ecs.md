# Module: ecs

Contract only.

## Requirements (from the human)
- A World is a set of entities simulated together: one entt registry, one hierarchy, one event bus, one scene index, one queue of deferred operations. It has no clock, no pause, no scheduler and no update phases: a system is a function registered in eventloop on a Clock the caller chooses. (confirmed)
- Several worlds exist at once in one process: the client already needs two (the game and a preview, such as a character in a menu), the editor has an edit world and a play world, a server has many instances. All state lives in the World. (confirmed; the preview as its own world follows from chat 2026-12-17)
- The hierarchy must not become a bottleneck in a TOTK-like world, and MMO features (threads, SIMD, sync of one world between servers) must extend this module, not rework it. Game 1: tens to hundreds of entities, depth up to 10. (confirmed)
- Every entity has a Name, unique among siblings; a conflict gets a suffix, as in Godot. (confirmed)
- References to entities in files and in the editor are NodePaths (ADR-029). Runtime code holds entt::entity. (confirmed)
- Structure changes are deferred to a sync point, except creation and adding a component, which are immediate. A new entity is Detached until attached. A later move to full deferral (emplace too) is possible. (confirmed, option 7A)
- A detached tree may be linked at once, before it is attached. This lets a scene be built in one call and attached later. (decided 2026-12-30, Q-041 A)
- Events: engine structural events, entt component signals and an open set for games. Two kinds: broadcast and addressed. A Ready event comes children-first, as _ready in Godot. (confirmed)
- Destroying a World sends `WorldClosing` before anything else of its destruction, so that bindings and other holders can release it. (confirmed 2026-12-19)
- entt is not hidden: the World gives full registry access; the module adds only operations that keep invariants. Thin per-use wrappers over World (the Node facade) live in module scene, not here. (confirmed 2026-12-19)
- World snapshot, entity ids across processes and waiting in other threads come later (Q-023, Q-024). (confirmed)

## Purpose
Owns the entity world: lifetime, hierarchy, names, scene membership, deferred structure changes, structural events.
NOT transforms (scene, math), NOT the Node facade (scene), NOT scene files, NOT instantiating a scene (scene_loader, built on this module), NOT scheduling of systems (eventloop).

## Public API
- `World`: the owner of everything above. Plain class, many may exist. `registry()` gives the whole `entt::registry`.
- `Entity` is `entt::entity`. Components of the module: `Name`, `Parent`, `Children` (ordered list), `SceneMember` (scene instance id), `Detached` (empty tag).
- Immediate: create an entity (Detached, with a Name), add or read ordinary components through the registry.
- Immediate, between Detached entities only: `link_detached(parent, child, index)` puts a child under a parent inside a detached tree. No event is sent and nothing is queued.
- Queued until the sync point: `attach` (a detached root to a parent, or as a root of a scene instance, at an index), `reparent`, `destroy`, `move_child`, `set_name`, `queue_remove` of a component.
- `flush(world)` is the sync point. A helper registers it through eventloop on `stage::flush` (80) of the clock the caller passes.
- `world.view<...>()` is `registry().view` with `Detached` excluded. `registry().view` sees everything.
- Queries: parent, children, scene entities, `find(from, path)`, `path_of(entity)`, `queued_for_destroy`, the hierarchy change journal, the list of registered component types, `entity_count()`, `attached_count()`.
- Structural events: `EnteredWorld`, `Ready`, `ExitingWorld`, `WorldClosing`, `Reparented`, `ChildOrderChanged`. A game declares its own event types.
- Broadcast events: a bus in the World (entt dispatcher and sink) with subscribe by event type. Addressed events: a listener bound to one entity and one event type.
- `entered(world, entity)`: an awaiter that resumes after Ready of that entity.
- A helper registers a component type in entt::meta with a component marker.

## Consumer summary
- A World is created and owned by the caller; its systems are ordinary eventloop callbacks that take `World&`.
- A new entity is Detached (B1) and invisible to `world.view` (B2) until its attach runs in flush (B5). Setup on it is immediate (B3).
- A detached tree can be linked at once with `link_detached` (B26). It stays Detached and sends no event until its root is attached (B27).
- Structure changes (attach, reparent, destroy, rename, component removal) are applied in flush in call order (B4). A destroyed entity stays alive until flush (B8). An operation on an entity that died before flush is skipped (B9).
- `entity_count()` and `attached_count()` give counts; `attached_count()` changes only at flush (B31).
- Attach takes a root that has no parent (B28). Events are sent only for attached entities (B30).
- After flush, Entered comes parents-first, then Ready children-first (B5, B17). `entered(world, e)` resumes after Ready (B20).
- Destroying a World sends `WorldClosing` first, once (B25). Release any binding or handle that refers to the World there.
- Names are unique among siblings; a conflict gets a suffix (B11). `find` takes a NodePath and returns empty if absent (B12).
- Do not subscribe one broadcast listener per entity; use an addressed listener (B18, Design rules).
- Change `Parent`, `Children`, `Detached` only through World methods (Design rules). Reading them is free.
- Loop thread only (Threading model).

## Threading model
Now: every World call, flush, events and `entered` run on the loop thread. The reason: the entt registry is not thread safe, and creation and adding a component are immediate (option 7A), so a call from another thread would write the registry while a system reads it. Deferral alone does not make a call thread safe; the queue itself must accept several producers.
Seam for later (no code now):
- The deferred operations (`attach`, `reparent`, `destroy`, `move_child`, `set_name`, `queue_remove`) take entity values and return nothing, so their queue can become multi-producer without an API change. Operations from different threads then have no fixed order between threads.
- `queued_for_destroy` must then be answered from the queue, not from a tag on the entity.
- Subtrees of different roots are independent, so flush can process them in parallel.
- Moving to full deferral (7B) makes the whole mutation side thread safe.
- `link_detached` is immediate: it is safe only on the loop thread, as all immediate calls.
wasm has one thread, so the present rule agrees with docs/constraints.md.

## Behavior rules
- B1: Creating an entity returns a live entity with `Detached` and a `Name`, no `Parent`, no `SceneMember`.
- B2: `world.view` never returns a Detached entity. `registry().view` does.
- B3: Adding, reading and changing ordinary components is immediate, on Detached and attached entities.
- B4: `attach`, `reparent`, `destroy`, `move_child`, `set_name` and `queue_remove` take effect in `flush`, in call order. `link_detached` is the only immediate change of `Parent` and `Children` (B26).
- B5: `flush` of an attach removes `Detached` from the whole subtree, sets `Parent`, `SceneMember` and the scene index, then sends `EnteredWorld` parents before children, then `Ready` children before parents (siblings in `Children` order).
- B6: `reparent` keeps the subtree and sends `Reparented` (old and new parent) and `ChildOrderChanged` for both parents.
- B7: A request that would make an entity its own ancestor is dropped at flush and reported with `check` (ECS_HIERARCHY). `link_detached` checks the same at its call and changes nothing.
- B8: A destroyed entity stays alive and visible until `flush`; `queued_for_destroy` is true. At flush `ExitingWorld` goes children before parents, then the whole subtree is destroyed and removed from the parent's `Children` and the scene index.
- B9: A queued operation whose entity is dead at flush is skipped without a report.
- B10: Operations queued during a flush (by listeners) run in a further pass of the same flush, until the queue is empty. There is no pass limit. In dev builds `check` (ECS_HIERARCHY) reports once per flush when it passes 1000 passes; behavior does not change (default).
- B11: Sibling names are unique. A conflict on attach, reparent, `set_name` or `link_detached` adds a numeric suffix. Roots are unique per scene instance. A name that is empty, contains `/`, or is `.` or `..` is reported with `check` and replaced by `Entity` (default).
- B12: `find(from, path)` returns the entity or empty. A path is relative with `..` allowed, or absolute from the scene root with a leading `/`.
- B13: `path_of(entity)` returns the absolute path; empty for a Detached entity.
- B14: `Children` order is attach order, or the given index, or changed by `move_child`; each change sends `ChildOrderChanged` (only for attached parents, B30).
- B15: A root has no `Parent`. `Children` appears at the first child and stays, empty, after the last one leaves (default).
- B16: Destroying a scene instance destroys all its entities in one batch; `ExitingWorld` is sent once per entity that is attached.
- B17: Structural events are delivered during flush, after each pass, never inside the call that queued the change.
- B18: An addressed listener is called only for events whose entity it is bound to. It is removed after `ExitingWorld` reached it.
- B19: The hierarchy journal lists the entities whose `Parent` or `Children` changed in the last flush. It is valid until the next flush.
- B20: `entered(world, e)` resumes after Ready of `e` with true. It resumes with false if `e` is destroyed first.
- B21: `registry().destroy` on an entity in the hierarchy is repaired at the next flush (removed from the parent's `Children`, its children queued for destroy) and reported with `check` (ECS_HIERARCHY) (verify entt destroy-listener limits).
- B22: Two Worlds are independent: no operation on one changes the other.
- B23: A component type that was not registered works in the World but is not listed among the registered component types.
- B24: A call with a null or stale entity returns empty or false (ADR-009, rule 2).
- B25: Destroying a World sends `WorldClosing` once, before any other event of its destruction. Then its entities are destroyed as in B8 (children before parents), each attached one with `ExitingWorld`. A bus listener added during `WorldClosing` is not called for that World's destruction.
- B26: `link_detached(parent, child, index)` is immediate. It succeeds only when both entities are live, Detached and in this World, and the child has no `Parent`, and the link makes no cycle. On success it sets `Parent` on the child, inserts it in `Children` of the parent at the index (default: the end), and applies B11. It returns true. Otherwise it changes nothing, reports with `check` (ECS_HIERARCHY), and returns false.
- B27: `link_detached` sends no event and leaves `Detached` on every entity of the linked subtree. The subtree becomes visible to `world.view` only after its root is attached and the flush runs (B5).
- B28: `attach(root, parent, index)` is queued. At flush it requires that the root has no `Parent`. A root that has one is dropped and reported with `check` (ECS_HIERARCHY). Attach does not link the root's subtree again: children linked by `link_detached` stay as they are.
- B29: A Detached entity that is destroyed before its root is attached is released at flush without any event (B9, B30).
- B30: Structural events (`EnteredWorld`, `ExitingWorld`, `Reparented`, `ChildOrderChanged`) are sent only for entities that are attached at the time of the event. Detached entities send none.
- B31: `entity_count()` counts all live entities, Detached ones included. `attached_count()` counts live entities that are not Detached; a destroy queued for flush still counts until flush runs it (default).

## Design rules
- All state is in `World`; no global entity data (ADR-007). All types and free functions are in `arf::ecs`.
- Public headers include only `entt/entity/fwd.hpp` (verify it declares `entt::entity` and `entt::registry`). `entt/entt.hpp` is used nowhere. The full registry, `sigh` and `dispatcher` headers go into .cpp files and code that builds views.
- `Parent`, `Children`, `Detached` and `SceneMember` are changed only by World methods. Reading is free.
- `link_detached` is the only immediate method that changes `Parent` or `Children`. It accepts only Detached entities.
- Hierarchy links live only on entities that need them (no `Parent` on roots, no `Children` on leaves).
- A scene index maps a scene instance to its entities, so load and unload are batch operations (entt range calls for create and destroy).
- No entt groups on module components (default).
- A broadcast event has a few listeners (systems and modules), each finds the target through the event's entity field. A per-entity listener on a broadcast event is not allowed; use an addressed listener (table: entity to listeners).
- Component entt signals (construct, update, destroy) keep entt semantics, immediate. Structural events are queued and sent in flush.
- `Children` is a small vector of entities (verify the alias in common).
- Check group ECS_HIERARCHY, declared with `arf_check_group` (ADR-022).

## Test strategy
doctest, `tests/ecs_test.cpp` (ADR-010). The World is headless, so no fakes are needed. Tests flush by hand and check B1 to B30. Event order (B5, B8, B17, B25) is recorded by test listeners. B10 uses a listener that queues a chain of 100 operations. B20 uses `FakeLoop` (tests/eventloop_fake.h). B22 uses two Worlds. Test components live in `tests/`.
- Detached tree: `link_detached` builds a three-level tree; `world.view` does not see it; no event is recorded before flush (B26, B27, B2).
- `link_detached` with an attached parent, with a child that already has a parent, and with a cycle each return false and change nothing (B26).
- Sibling name conflict in `link_detached` adds a suffix at once (B11).
- Attach of a root that has a parent is dropped at flush with one report (B28).
- Destroy of a Detached entity before attach sends no event (B29, B30); destroy of an attached one sends `ExitingWorld` (B8, B30).
- Attach of a linked tree: after flush the whole subtree is attached and events come parents-first for Entered and children-first for Ready (B5).
- Counts: entity_count and attached_count with a Detached tree and a destroy queued before flush (B31).
Open check: B21 depends on what entt allows inside a destroy listener.

## Decisions
- Global: ADR-006, ADR-007, ADR-009, ADR-022, ADR-024, ADR-029, ADR-031.
- Module decisions: the Node facade is in module scene (scene.md), so ecs has no dependency on it (2026-12-19); `link_detached` for detached trees (2026-12-30, Q-041 A).
- Open: Q-023 (world snapshot, ids across processes), Q-024 (awaiting in other threads), Q-025 (how component writes reach the UI bridge, the write API of ecs). None blocks the contract of this module.
- Before implementation: docs/libs/entt.md is enough for the registry, views and signals.
