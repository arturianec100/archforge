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
- Copies of an observable or computed share one node. The node is freed when its last copy is destroyed: confirmed (2026-12-23; UI bindings capture copies).
- Nested tracking regions: a read is recorded only in the innermost region (a reaction body or a computed being evaluated): confirmed (design report, approved 2026-12-22).
- A React-like render tracks every read. That choice belongs to gui; the mechanism is a reaction here: confirmed.
- No dependency on eventloop, ecs, RmlUI or rendering. A flush is a plain function that its owner calls: confirmed.
- Each gui Context has its own graph (2026-12-24): confirmed.

## Purpose
Headless reactive state for the UI: observable values, computed values, reactions and collection patches, with their lifetime rules.
It is NOT game data (ECS, scene and resources hold it, ADR-031), NOT UI elements or property bindings (gui), NOT the bridge from ECS changes (gui, Q-025 option C: sampled bindings).

## Public API
- `observable<T>`: holds a value. Reads: `value()`, implicit conversion to `const T&`, explicit conversion to bool, `operator->` for class types. Writes: `operator=` and `set`. A copy is another handle to the same node. Moving leaves the source empty (B18).
- `computed<T>`: a value computed by a function that reads other nodes. Read like an observable, never written (B11). Copies share the node, as for observable.
- `observable_vector<T>` and `observable_map<K, V>`: insert, erase, move (vector only), replace. Each write emits one `list_patch<T>` or `map_patch<K, V>`. A read of any element, of the size or an iteration is a dependency on the whole collection.
- `Reaction`: a function that runs once at creation, then in flush after its dependencies change. Owned by a `ReactionHandle`; destroying the handle removes the reaction.
- `on_patch`: a subscription that receives each patch of a collection once, in write order, instead of rerunning.
- `Graph`: owns nodes, the queue and the tracking state. `Graph::flush()` runs the queue of that graph for one frame. The free function `flush()` is the flush of the default graph. Each graph's flush is registered by its owner on stage effects (eventloop): the engine for the default graph, each gui Context for its own graph.

## Consumer summary
- Keep UI-only state and derived values in `observable<T>` and `computed<T>`. Saved game data stays in its source (ADR-031).
- Copies share one node: a write through any copy is seen by all of them (B18).
- Writes are visible to reads at once; reactions run only in flush (B3, B9).
- A read inside a reaction or a computed registers a dependency in the innermost region; passing or copying an observable does not (B6, B22).
- A reaction runs once when created, then in flush (B4).
- A reaction that writes its own dependency runs again in the same flush, up to the round limit (B9, B10).
- Destroy a `ReactionHandle` to stop its reaction. Destroying the last copy of a node, in any order, is safe; during a flush the removal waits for the flush end (B12, B13).
- Collections emit patches in write order (B14, B15). Use `on_patch` for per-item updates (B16).
- Loop thread only (Threading model).

## Threading model
Loop thread only: creating, copying, moving and destroying nodes, writing, reactions and flush. Reason: the queue, the tracking state and the copy counts are not synchronized, and the UI runs on the loop thread (ADR-013). Other threads post work to the loop (eventloop `post`). This agrees with constraints.md (single-threaded first games).

## Behavior rules
- B1: A write that changes the value marks its direct dependents dirty. A write of a value equal to the current one (operator== true) changes nothing. For types without operator==, every write counts as a change.
- B2: A reaction is queued at most once per round. A second change before it runs does not queue it again.
- B3: Reactions run only inside flush, never inside a write.
- B4: A reaction runs once when created, to collect its dependencies. Later it runs only in flush.
- B5: Each run collects the dependencies anew. A dependency the reaction no longer reads is dropped.
- B6: Inside a reaction or a computed, a read of `value()`, a conversion or `operator->` registers a dependency in the innermost region. Outside them nothing is registered. Copying or passing an observable is not a read.
- B7: `computed<T>` is lazy. A read recomputes it only if a dependency changed since its last run. A result equal to the previous one does not dirty its dependents.
- B8: A computed reached through two paths is computed once per change. No reaction sees a mix of old and new values.
- B9: A write inside a reaction takes effect at once. The reactions that depend on it are queued for the current flush as a new round.
- B10: A flush runs at most `max_effect_rounds` rounds (default 100). If work remains after the last round, the queue is cleared, values keep their last state, and `check` (group OBSERVABLES) reports the ids of the reactions of the last round (default).
- B11: A write inside a computed function is a violation. `check` reports it and the write is ignored.
- B12: Destroying a `ReactionHandle` removes the reaction's edges and its queued run. A reaction that destroys its own handle finishes its current run first.
- B13: Destroying the last copy of an observable or computed removes its node and all edges to it, in either destruction order. If that happens during a flush, the removal waits until the flush ends; until then the node stays readable.
- B14: `observable_vector` writes are insert, erase, move and replace. Each emits one `list_patch` with an index, in write order.
- B15: `observable_map` writes are insert, erase and replace. Each emits one `map_patch` with its key, in write order.
- B16: A patch subscription (`on_patch`) receives each patch once, in order, in flush. A dependency on the whole collection reruns once per round, not once per patch.
- B17: `value()` returns `const T&`. The reference stays valid until the next write to that observable.
- B18: Copies of an observable or computed share one node: a write through any copy is visible through all of them. Copying costs one count increment and copies neither the value nor the edges. Moving leaves the source empty. An empty observable (default-constructed or moved-from) ignores writes; reads return a default-constructed `T`; `check` (OBSERVABLES) reports both.
- B19: A flush with an empty queue does nothing and may be called from any stage.
- B20: Edges hold weak references (index and generation). An edge whose node is gone is skipped without a violation.
- B21: Destroying a Graph while any of its nodes is alive is a violation: `check` reports it, and the nodes are released without running their reactions.
- B22: Nested regions: a computed evaluated inside a region is tracked by its own region. The outer region depends on the computed node only, not on the computed's sources.

## Design rules
- Nodes live in an arena of their graph. Edges hold `handle<T>` values (index and generation), never pointers (B20).
- Copy counts are plain integers, changed on the loop thread only. A node is freed when its count reaches zero; the free waits during a flush (B13).
- Shared ownership of nodes departs from ADR-003's recommendation, which allows a module to depart with a reason here. Reason: UI bindings capture copies of observables in closures, and a closure must keep its node alive without a reference to the graph. Reactions and computed functions live in the arena, and their closures hold copies of nodes. Nodes hold no reference to reactions, so the module's own edges make no cycle. A closure that captures its own node is a cycle the module does not detect.
- `observable<T>` and `computed<T>` require `T` to be default-constructible (B18).
- Each reaction has an id (creation order) that appears in reports.
- Callbacks are `move_only_function<void()>` (common).
- A write to a node without edges allocates nothing.
- Equality uses `operator==` when the type has it; otherwise every write changes the value.
- Edge lists use `small_vector` from common.
- The config key `max_effect_rounds` is read when a graph is created; default 100.
- Vector and map collections use entt runtime reflection container support. A flat map from boost needs its own traits (verify).
- Public headers include no eventloop, ecs or gui header.
- Check group OBSERVABLES, declared with `arf_check_group` (ADR-022).

## Test strategy
doctest (ADR-010), in tests/observables_test.cpp. No fakes: a graph is plain data. Tests create their own graph and call its flush by hand.
- Cover B1 to B17 and B19 directly. Count computations for B8 (diamond). A chain of 150 reactions that write each other covers B9 and B10: 100 rounds, a check report, and an empty queue afterwards.
- Copies (B18): a write through one copy is seen through another; the node is freed when the last copy goes (a counter in a closure destructor of a computed); a moved-from observable is empty and ignores writes.
- Destruction in both orders under ASan (B12, B13, B20). Destruction during a flush waits for the flush end (B13).
- B11 and B21: the value is kept and `check` reports.
- Nested regions (B6, B22): a read inside a computed, read from a reaction, registers the computed only.
- Two graphs flush independently: a reaction in one does not run in the flush of the other.
- A small reflected struct covers the vector and map element types.
- Open: entt container support for flat maps (verify before the B15 test).

## Decisions
- Global: ADR-031, ADR-007 (Graph is a class; the default graph is free functions), ADR-009, ADR-013, ADR-022, ADR-024.
- ADR-003 departure: shared node ownership, reason in Design rules.
- Q-025 option C (sampled bindings from gui; no change events from ecs) is the chosen bridge. Its whitelist is in gui (gui open item 2).
