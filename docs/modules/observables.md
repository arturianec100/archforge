# Module: observables

Contract only. Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Model like MobX: a write through `operator=` or `set` marks the dependents; a read inside a reaction or a computed registers a dependency. Reads go through `value()` and the conversion operators: confirmed.
- Sources of truth stay in ECS, scene and resources (ADR-031). observables holds UI-only state and values derived from them: confirmed.
- Reactions run in the effects stage of the frame, after structure changes, never inside a write. No transactions: confirmed.
- A reaction runs at most once per round of a flush, however many of its dependencies changed: confirmed.
- A reaction may write its own dependencies. The rounds of one flush are limited; the limit is 100 by default and a config key sets it: confirmed (the value is a default).
- Collections (vector, map) emit patches: insert, erase, move, replace. A subscriber takes the patches or the whole collection. Vectors and flat maps work with entt runtime reflection: confirmed.
- A subscription is owned by its handle. Destroying any node, in either order, leaves no dangling edge: confirmed.
- A React-like render tracks every read. That choice belongs to ui_rml; the mechanism is a reaction here: confirmed.
- No dependency on eventloop, ecs, RmlUI or rendering. The flush is a plain function that the engine calls: confirmed.

## Purpose
Headless reactive state for the UI: observable values, computed values, reactions and collection patches, with their lifetime rules.
It is NOT game data (ECS, scene and resources hold it, ADR-031), NOT UI elements or property bindings (ui_rml), NOT the bridge from ECS changes (ui_rml).

## Public API
- `observable<T>`: holds a value. Reads: `value()`, implicit conversion to `const T&`, explicit conversion to bool, `operator->` for class types. Writes: `operator=` and `set`. Not copyable (B18).
- `computed<T>`: a value computed by a function that reads other nodes. Read like an observable, never written. The function must not write (B11).
- `observable_vector<T>` and `observable_map<K, V>`: insert, erase, move (vector only), replace. Each write emits one `list_patch<T>` or `map_patch<K, V>`. A read of any element, of the size or an iteration is a dependency on the whole collection.
- `Reaction`: a function that runs once at creation, then in flush after its dependencies change. Owned by a `ReactionHandle`; destroying the handle removes the reaction.
- `on_patch`: a subscription that receives each patch of a collection once, in write order, instead of rerunning.
- `flush()`: runs the queue for one frame. The engine registers it on the presentation clock at stage::effects (eventloop).
- `Graph`: a class that owns nodes, the queue and the tracking state. Free functions and the UI use a default graph; tests create their own.

## Consumer summary
- Keep UI-only state and derived values in `observable<T>` and `computed<T>`. Saved game data stays in its source (ADR-031).
- Writes are visible to reads at once; reactions run only in flush (B3, B9).
- A read inside a reaction or a computed registers a dependency; passing the observable somewhere does not (B6).
- A reaction runs once when created, then in flush (B4).
- A reaction that writes its own dependency runs again in the same flush, up to the round limit (B9, B10).
- Destroy a `ReactionHandle` to stop its reaction. Destroying an observable or a handle, in any order, is safe (B12, B13).
- Collections emit patches in write order (B14, B15). Use `on_patch` for per-item updates (B16).
- Loop thread only (Threading model).

## Threading model
Loop thread only: creating and writing nodes, flush and reactions. The reason: the queue and the tracking state are not synchronized, and the UI runs on the loop thread (ADR-013). Other threads post work to the loop (eventloop `post`). This agrees with constraints.md: first games are single-threaded, and wasm has one thread.

## Behavior rules
- B1: A write that changes the value marks its direct dependents dirty. A write of a value equal to the current one (operator== true) changes nothing. For types without operator==, every write counts as a change.
- B2: A reaction is queued at most once per round. A second change before it runs does not queue it again.
- B3: Reactions run only inside flush, never inside a write.
- B4: A reaction runs once when created, to collect its dependencies. Later it runs only in flush.
- B5: Each run collects the dependencies anew. A dependency the reaction no longer reads is dropped.
- B6: Inside a reaction or a computed, a read of `value()`, a conversion or `operator->` registers a dependency. Outside them nothing is registered. Passing an observable, or a reference to it, is not a read.
- B7: `computed<T>` is lazy. A read recomputes it only if a dependency changed since its last run. A result equal to the previous one does not dirty its dependents.
- B8: A computed reached through two paths is computed once per change. No reaction sees a mix of old and new values.
- B9: A write inside a reaction takes effect at once. The reactions that depend on it are queued for the current flush as a new round.
- B10: A flush runs at most `max_effect_rounds` rounds (default 100). If work remains after the last round, the queue is cleared, values keep their last state, and `check` (group OBSERVABLES) reports the ids of the reactions of the last round (default).
- B11: A write inside a computed function is a violation. `check` reports it and the write is ignored.
- B12: Destroying a `ReactionHandle` removes the reaction's edges and its queued run. A reaction that destroys its own handle finishes its current run first.
- B13: Destroying an observable or a computed removes all edges to it. Either destruction order leaves no dangling edge.
- B14: `observable_vector` writes are insert, erase, move and replace. Each emits one `list_patch` with an index, in write order.
- B15: `observable_map` writes are insert, erase and replace. Each emits one `map_patch` with its key, in write order.
- B16: A patch subscription (`on_patch`) receives each patch once, in order, in flush. A dependency on the whole collection reruns once per round, not once per patch.
- B17: `value()` returns `const T&`. The reference stays valid until the next write to that observable.
- B18: Copying an observable copies its value, not its edges. Moving an observable that has edges is a violation: `check` reports it, the edges are dropped, and the value is moved.
- B19: A flush with an empty queue does nothing and may be called from any stage.

## Design rules
- Nodes live in an arena of their graph. Edges hold `handle<T>` values (index and generation), never pointers.
- A graph is a class (ADR-007). The module keeps one default graph for the free functions.
- Each reaction has an id (creation order) that appears in reports.
- Callbacks are `move_only_function<void()>`, as in eventloop.
- A write to a node without edges allocates nothing.
- Equality uses `operator==` when the type has it; otherwise every write changes the value.
- Edge lists use a small inline container (verify the alias in common).
- The config key `max_effect_rounds` is read when a graph is created; the default is 100.
- Vector and map collections use entt runtime reflection container support. A flat map from boost needs its own traits (verify).
- Public headers include no eventloop, ecs or ui header.
- Check group OBSERVABLES, declared with `arf_check_group` (ADR-022).

## Test strategy
doctest (ADR-010), in tests/observables_test.cpp. No fakes: a graph is plain data. Tests create their own graph and call flush by hand.
Cover B1 to B16 and B19 directly. Count computations for B8 (diamond). A chain of 150 reactions that write each other covers B9 and B10: 100 rounds, a check report, and an empty queue afterwards. B12 and B13 run in both destruction orders under ASan. B11 and B18 check that the value is kept and that `check` reports. A small reflected struct in the tests covers vector and map element types.
Open: entt container support for flat maps (verify before the B15 test).

## Decisions
Global: ADR-031, ADR-007, ADR-009, ADR-013, ADR-022, ADR-024.
Open: Q-025 (how ECS changes reach the UI bridge). It does not block this contract.
