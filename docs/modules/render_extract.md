# Module: render_extract

Contract only. Headers and .cpp files are written from this doc by an implementation agent.
Limit: 200 lines.

## Requirements (from the human)
- Any module or game contributes draw data. Core components come first; game components are registered at start. (confirmed, 2026-12-25)
- Lights: directional, point and spot in v1. (confirmed)
- Shadows in v1. Directional and spot lights cast shadows; point lights do not. (confirmed)
- Light and shadow values depend on the quality level: strategic choices through materials and shader variants, numeric values through config. (confirmed)
- Light intensities are physical: lumens for point and spot, lux for directional. Conversion is done here (ADR-034). (confirmed, 2026-12-25)
- The snapshot is rebuilt in full every frame. (confirmed)
- CPU frustum culling in v1 on Compatibility and Null. Compute culling on Advanced later. (confirmed)
- Extraction runs on the loop thread. Its inputs and outputs are plain data, so it can move to a worker later. (confirmed)
- A steady frame allocates no memory. All buffers are sized at start from config, so spikes show before device tests. (confirmed)
- Layer masks are required. (confirmed)
- The editor uses the same extraction without a running game. (confirmed)
- Transparency comes from the material's blend field (Opaque, AlphaBlend, AlphaCut; materials). (confirmed, 2026-12-25)

## Purpose
Each frame, reads the ECS world and turns it into plain render data: culled draw items for each view, lights with their converted intensities, shadow views and the frame light block. Owns the instance slot pool and the core render components.
It is NOT GPU work (renderer), NOT material values or definitions (materials), NOT world and scene state (ecs, scene), NOT shader generation (shader_gen), NOT game-specific component logic (game extractors).

## Public API
- Extractor: one per application. Built at start from ExtractConfig. Holds the registered extractors, the slot pool and all buffers. Passed by reference (ADR-007).
- on_component<C>(fn): registers the extractor for component type C. Valid only before the first frame (B20).
- ExtractFn<C>: bool fn(const C& component, const ExtractContext& ctx, Collector& out). Returns false when the component's data is invalid.
- ExtractContext: the entity's world transform (Transform3D), the view's layer mask and the view's frustum.
- Collector: add_item(DrawItem) and add_light(LightDesc). The only way an extractor emits data.
- DrawItem: MeshHandle, surface index, MaterialInstanceHandle, world transform, layer mask, casts-shadow flag.
- LightDesc: kind (LightKind: Directional, Point, Spot), position, direction, colour (linear), intensity (lumens for point and spot, lux for directional), range (metres, point and spot), spot outer angle (radians), casts-shadow flag, window_power (numeric).
- Extractor::frame(world, views): builds FrameOutput. The game and the editor call the same function.
- FrameOutput: the renderer FrameSnapshot (items, shadow views, frame light block) and counts for FrameStats.
- Extractor::apply_config(ExtractConfig): applies numeric changes from the next frame (B15, B16).
- Core components: MeshInstance (mesh, surface material instances, casts-shadow flag), DirectionalLight, PointLight, SpotLight, RenderLayers (uint32_t mask, default 1).

## Consumer summary
For game code and the editor, which call this module.
- Create one Extractor at start, after the renderer exists. Register game components with on_component before the first frame (B20).
- Call frame(world, views) once per frame. Pass the snapshot to the renderer (renderer B21).
- Extractors read the world and emit only through Collector. They never change the world (B11).
- Items and lights are dropped, not drawn, when a pool or a limit is reached. Each limit logs once (B6, B8, B17).
- RenderLayers masks decide what each view sees (B4).
- Light intensities are given in physical units; the conversion is done here (B14, B18).
- Loop thread only (Threading model).

## Threading model
Loop thread for all calls in v1. The Extractor object owns all state (the pool, the registered functions and the buffers). Nothing is global or thread-local (ADR-007). Inputs are read-only world data; outputs are plain values. Moving frame() to a worker later changes the caller, not the extractors (B22).

## Behavior rules
- B1: frame() rebuilds the whole FrameOutput from the world on every call. Only pool slots persist between frames.
- B2: A MeshInstance with N surfaces emits N draw items, one per surface, in surface order.
- B3: A surface without a material instance uses the default surface material from res://engine/materials/. One log per entity.
- B4: An item is emitted for a view only if its RenderLayers mask and the view's layer mask share a bit.
- B5: For each view, an item whose world AABB lies fully outside one of the six frustum planes (math B10, B11) is not emitted. Straddling boxes are emitted.
- B6: Directional lights are always candidates. Point and spot lights are candidates only when their range sphere touches the view frustum. At most render.max_active_lights are emitted. Directional lights come first, then the rest by distance to the view origin. When the limit is first exceeded, one log; it repeats only after the count drops below the limit.
- B7: Shadow views: one per casting directional light (render.shadow_cascades views; v1 accepts 1) and one per casting spot light, for at most render.shadow_casters lights chosen as in B6. A light beyond that has no shadow view; one log. Shadows are off when render.shadows is off.
- B8: Each MeshInstance item uses one pool slot. The slot stays while its component and entity live. It is released when the component is removed or the entity is destroyed (through ecs deferred removal). When the pool is full, the item is dropped; one log per frame.
- B9: FrameOutput holds plain data only: handles, bytes and numbers. No entity id and no ECS reference (renderer B4).
- B10: The pass comes from the material's blend field: Opaque and AlphaCut go to the opaque pass, AlphaBlend to the transparent pass. AlphaCut items also go to the shadow passes. Sort order is renderer B6.
- B11: An extractor reads the World and writes only through Collector. It cannot add or remove components.
- B12: An extractor that returns false is skipped. One check logs the component type and entity.
- B13: The same world and views give the same item list in the same order. Items are ordered by pool slot index before the snapshot is built.
- B14: Light intensity conversion, point and spot: I = lm / 4π for point; I = lm / (2π (1 − cos θ_outer)) for spot. Directional: lux is passed unchanged. The light's colour is multiplied by I, and the result is written to the light block (ADR-034).
- B15: A numeric change through apply_config (exposure is renderer's, not this module's) applies from the next frame. A strategic change (render.quality, render.shadows, render.bloom) is applied by the renderer's rebuild path and materials reload (ADR-033); this module's output for the next frame reflects the new value.
- B16: A change of shadow map size is a renderer size change (renderer B15, B44). A change of render.pool_slots or render.max_draw_items at run time is a check and is ignored.
- B17: A steady frame allocates no memory. Pools, item lists and the light block are reserved at start from config. Exceeding render.max_draw_items drops the item; one log per frame.
- B18: The frame light block holds up to 32 entries (renderer B41). Each entry is the converted colour × intensity (or lux), position or direction, range, spot cone values, window_power and shadow view index or -1. When more than 32 lights are emitted, B6 already caps the count, so the block never overflows.
- B19: FrameStats counts (renderer B16): items emitted, items culled, lights emitted, lights dropped, shadow views, slots in use. They feed renderer FrameStats.
- B20: on_component is valid only before the first frame(). A later call is a check and is ignored.
- B21: Shadow views are returned in FrameOutput. They are submitted with the snapshot before the main view (renderer B5).
- B22: Extractors take no state from outside their arguments. A test runs two Extractor instances on the same world and compares their output.
- B23: The editor calls frame() with its own world and views, with no running game loop. Transforms are the current values; no interpolation is applied.

## Design rules
- Core components are reflected structs (ADR-024) so the inspector shows them.
- A MeshInstance has at most 8 surfaces (compile-time constant). More is a check at the component's first frame; the extra surfaces are not drawn.
- The frame light block is a fixed array of 32 entries (renderer B41). Its layout is generated by shader_gen for the lighting aspect and bound PerFrame.
- Shadow views are RenderViews with is_shadow set. Their caster items use the depth-only variant of each material (shader_gen, renderer design rules).
- Culling uses the mesh's local AABB from renderer, transformed by the item's world transform.
- Layer masks are uint32_t values.
- Config keys with their classes are listed in config.md (ADR-033). This module reads: render.quality (strategic, through materials), render.shadows (strategic), render.shadow_map_size (numeric), render.shadow_casters (numeric), render.shadow_cascades (numeric; v1 accepts 1, others are logged and set to 1), render.shadow_distance (numeric, metres), render.max_active_lights (numeric), render.draw_distance (numeric, metres), render.pool_slots (4096, fixed at start), render.max_draw_items (8192, fixed at start).
- Quality presets set the numeric defaults in config (config.md). A key set explicitly by a layer overrides the preset (config B15).
- Light window function (the falloff shape beyond the inverse square) is chosen by the lighting aspect in shader_gen (strategic). Its numeric fields range and window_power are LightDesc values.

## User messages
None.

## Test strategy
Tests use doctest (ADR-010) in tests/render_extract_test.cpp. Real ecs World (in-process, no GPU). Renderer Null backend (renderer B2). Clock fake.
- Two frames of an unchanged world give identical lists (B1, B13).
- A MeshInstance with 3 surfaces gives 3 items in order (B2). A missing material gives the default and one log (B3).
- Disjoint layer masks emit nothing (B4).
- An AABB fully outside one plane is not emitted; a straddling box is (B5).
- 20 lights with a limit of 16: directional first, nearest next, one log (B6). Range test for point and spot (B6).
- Shadow caster limit with one log (B7). shadows off gives no shadow views (B7). Caster items use the depth-only variant (B7).
- Point light intensity: 1000 lm gives I = 1000 / 4π cd (golden value). Spot light with 1000 lm and 30° outer gives the golden value of B14. Directional lux passes unchanged (B14).
- Slot kept for the same entity across frames; released on destroy; a full pool drops with one log (B8).
- Pass from blend, including AlphaCut in shadow passes (B10). An extractor returning false is skipped with one log (B12).
- A steady frame of 100 frames allocates nothing. The test binary overrides operator new and counts calls (B17). The override is test code only.
- on_component after the first frame is ignored with a check (B20).
- Two Extractor instances give identical output (B22).
- Editor path: frame() works with no loop tick (B23).
- apply_config: shadow size change is passed to the renderer (B16); pool size change is refused (B16).
- Frame light block: entries beyond the active count are not written; 32 entries are the maximum (B18).
- A strategic change of render.quality or render.bloom takes effect in the next frame's output (B15).
Not in doctest: visual correctness (renderer B23), culling feel, timings on the Nokia 5.4 (renderer FrameStats).

## Decisions
- Global ADRs followed: ADR-007, ADR-022, ADR-023, ADR-024, ADR-032, ADR-033, ADR-034.
- Module decisions, 2026-12-25 (no ADR): core component set; CPU culling in v1; loop thread; pool owned by the Extractor (M-1); 8 surfaces per MeshInstance; shadow kinds; shadow views are views; config keys as in config.md; the light window function is an aspect choice.
- Open: the ecs component API that this module reads (ecs.md not supplied; Q-025 remains open).

