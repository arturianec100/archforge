# Module: scene_loader

Contract only. Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- The model is close to Godot: a scene is a tree of entities, and a scene can hold instances of other scenes, nested. (confirmed 2026-12-30)
- An instance stores differences from its base scene, not copies. An overridden value wins; every other value follows the base scene. Every field of every component can be overridden. (confirmed 2026-12-30)
- No scene inheritance in v1. An instance can get new children and another child order; children of the base scene cannot be removed. (confirmed 2026-12-30)
- An instance may add a component to a node of its base scene; it may not remove one. (confirmed 2026-12-30, Q-039 A)
- Instantiating a scene and attaching it to the world are different operations. The World is an argument of instantiate. (confirmed 2026-12-30)
- Instantiate links the whole tree at once, detached; attach is queued by ecs. (confirmed 2026-12-30, Q-041 A)
- One file type, `.scn`. A prefab (docs/terms.md) is an ordinary scene, and the word is not used in code. (confirmed 2026-12-30)
- Components stay on entities. There are no node types. (confirmed 2026-12-30)
- No local ids: overrides and references use NodePath. Entity references in components are NodePath in the file. (confirmed 2026-12-30)
- On rename or move of an entity, the editor repairs NodePaths in the scenes that are open at that moment only. A path that does not resolve is skipped with a warning and kept on save. (confirmed 2026-12-30, ADR-029)
- A reference to a scene or resource that does not resolve (missing file or wrong type) is skipped with a warning and kept on save, in `.scn` files. (confirmed 2026-12-30, Q-040 A)
- Time-sliced instantiation is not in v1. (confirmed 2026-12-30)

## Purpose
The scene resource, its instantiation into an ecs World, packing entities back into a scene, and the override rules.
It is NOT the file format and the component value kind (resource), NOT loading (resource_loader), NOT hierarchy, names and events (ecs), NOT transforms at run time (scene), NOT the inspector or the choice of which open scenes the editor repairs (editor).

## Public API
- `PackedScene`: a Resource (ADR-037), tag `scene_loader.scene`, version 1, category `scn`. It holds node records: the root and its descendants. A record is either an own node or an instance of another scene.
- Own node: name, parent NodePath, optional transform, clock binding, component values (resource component kind, resource.md).
- Instance node: `ResourceRef<PackedScene>` of the base scene, name, parent NodePath, overrides, added components, added children, child order.
- `instantiate(world, packed_scene)`: returns `expected<scene::Node, InstantiateError>`, the root of a detached tree. The tree is linked at once through ecs `link_detached`. Nothing is queued and no event is sent.
- `pack(node)`: returns a PackedScene from a node and its subtree. The editor saves it through resource.
- `repair_paths(packed_scene, base_scene_id, old_path, new_path)`: rewrites the NodePaths of one scene after a rename or move. The editor calls it for each open scene.
- `SceneInstance`: a component on the root of each instance. Holds the base scene reference and the data that was skipped (B9).
- `InstantiateError` (enum class): BadData, UnresolvedRoot.

## Consumer summary
For the app, game code and the editor.
- Load a PackedScene through resource_loader, then call `instantiate(world, scene)` (B1).
- The result is the root of a tree that is already linked and detached. Set it up, then `attach` it; Entered and Ready come at flush (B2, ecs B5).
- Instances of one scene are independent entity trees (B3).
- A nested instance takes its values from the base scene, then from its overrides; the outermost override wins (B4).
- A missing path, component, field or reference is skipped with a warning and survives a save (B8, B9, B10, B14).
- `repair_paths` is called by the editor for each open scene after a rename or move (B12).
- Loop thread only.

## Threading model
Loop thread only, as ecs and resource. No thread is created. Agrees with docs/constraints.md.

## Behavior rules
- B1: `instantiate` is synchronous. It reads no file and starts no load. Its root must already be resolved; an unresolved root is a caller violation: check, and the call returns UnresolvedRoot.
- B2: `instantiate` returns a detached root. Every entity of the tree is Detached, with names, hierarchy (linked at once through ecs `link_detached`), components and transforms set. It sends no structural event; events come at attach and flush (ecs B4, B5).
- B3: Two calls create two independent sets of entities.
- B4: Values are applied from the innermost base scene outwards: base values, then the overrides of each enclosing scene. The outermost override wins.
- B5: A node with a transform is tracked by scene (scene B1) with its clock binding, so RenderTransform is valid after `frame_update`.
- B6: `pack` of an instance stores only what differs from the base scene as resolved at that moment: changed values, added components, added children and a changed child order. A value equal to the base value is not stored.
- B7: Changing a base scene changes every value of its instances that is not overridden.
- B8: An override, an added child, a child-order entry or a component value whose NodePath does not resolve is skipped with one warning that names the scene and the path. The rest of the scene is instantiated.
- B9: Skipped data is kept in `SceneInstance` and written back by `pack` unchanged.
- B10: An override of a component or field that does not exist, or of a component whose type is not registered, is handled as B8 and B9.
- B11: If a base scene gains a child with the name of an added child, the base child keeps the name and the added child gets the suffix of ecs B11, with a warning.
- B12: `repair_paths` rewrites every NodePath of the given scene that points to the old path in that base scene: overrides, child-order entries, parents of added children, and entity references in component values, also through nested instances. It leaves other paths unchanged and touches no file.
- B13: A scene that instances itself, directly or through other scenes, fails to load (resource_loader B15).
- B14: A node whose base scene reference does not resolve (missing file or wrong type) is not created together with its subtree. One warning names the scene and the reference. The record is kept and written back by `pack` unchanged (B9). The rest of the scene is instantiated. The rule for a `res` file is resource B8, not this rule.
- B15: An instance may add components to a node of its base scene; it may not remove one. `pack` never writes a removal. Adding a component the base node already has is a field override (B4).
- B16: Entity references are resolved in one pass after the whole tree of the root is linked, before `instantiate` returns. A NodePath that resolves gives the entity. One that does not is handled as B8: the reference is null in memory and its path is kept for `pack`.

## Design rules
- The transform of a node is stored as Basis and origin (ADR-023). It is one overridable value (default).
- Name and parent of a base node cannot be overridden (default).
- Override key: (NodePath from the instance root, component type stable id, field stable id). The transform and the clock binding have reserved keys.
- Child order is stored as a list of child names per parent path; children not listed follow in their base order (default).
- An instance record holds added components only (B15).
- Component values in node records use the resource component kind (resource.md).
- An entity reference is a NodePath in the file. In memory it is the reflection type `EntityRef`, which holds the entt::entity (null until instantiate) and the NodePath text (default; see Decisions).
- PackedScene declares no file format of its own (ADR-032).
- Entities are created and linked through ecs methods only (`link_detached` for the tree, `attach` for the root).
- Free functions live in `arf::scene_loader`.

## Test strategy
doctest, `tests/scene_loader_test.cpp` (ADR-010). Headless: a real ecs World; PackedScene objects built in code; a fake ResourceSlots for references; a logging sink that records warnings.
- B1, B2, B3: an unresolved root gives UnresolvedRoot; no events before flush; the tree is linked and detached; two instances share no entity.
- B4, B6, B7: three levels of nesting; pack, change the base, instantiate again.
- B8 to B11: broken paths and fields warn once and survive pack.
- B12: rename in a nested base scene; entity references are repaired too.
- B14: a missing and a wrong-type scene reference each skip their subtree with one warning and survive pack. The same reference in a `res` file keeps resource B8's failure.
- B15: an added component on a base node works; pack never writes a removal.
- B16: an entity reference resolves after instantiate; a broken one is null and keeps its path.

## Decisions
- Global: ADR-006, ADR-007, ADR-009, ADR-012, ADR-023, ADR-029, ADR-032, ADR-037, ADR-039.
- Module decisions, 2026-12-30 (no ADR): overrides keyed by NodePath; no scene inheritance; no local ids; an instance adds components but does not remove them (Q-039 A); a missing or wrong-type scene or resource reference in a `.scn` is skipped and kept (Q-040 A; `.res` unchanged, default); the tree is linked at once and the root is attached later (Q-041 A).
- To confirm (default taken): the in-memory form of an entity reference is `EntityRef` with both the entity and the path (B16). If a different form is wanted, this rule and resource.md change together.
- Other modules changed for these decisions (same delta): resource.md (component kind, `.scn` rule for unresolved references), resource_loader.md (B14), reflection.md (kinds Component and EntityRef), serialization.md (reference codec kinds), ecs.md (`link_detached`, NodePath).
- Open: none blocks the contract.
