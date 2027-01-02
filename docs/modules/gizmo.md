# Module: gizmo

Contract only. Headers and .cpp files are written from this doc by an implementation agent.
Limit: 300 lines.

## Requirements (from the human)
- Immediate mode: the caller adds shapes during a frame; a frame shape is drawn in the frame it was added in. (confirmed)
- Shapes: line, box, sphere, capsule, cone, camera frustum, axes, grid, circle, arc. (confirmed)
- Editor handles are shapes built by gizmo: arrow (move), ring (rotate), plane square (move in two axes), scale cube. editor_viewport decides which handles show and how they are coloured. (confirmed)
- Line width is in CSS pixels, multiplied by the device pixel ratio, so a line looks the same on every screen. Default 2 CSS px; changeable in code and at run time. (confirmed)
- The colour of every shape is given by the caller. gizmo has no palette and no hover or active state. (confirmed)
- Depth modes: depth-tested (default) and on top (no depth test). Editor handles are on top. (confirmed)
- Two lifetimes: frame, and fixed step of a named clock (kept until a later fixed step of that clock adds shapes). Fixed-step shapes serve physics debug drawing, which comes later. (confirmed)
- Picking: each triangle of a handle carries a tag. editor_viewport finds the hit with the ray test of math. gizmo does no picking. (confirmed)
- Release builds (portal web and desktop release): every call does nothing and has no side effects. (confirmed)
- Text, labels and statistics overlays are not in gizmo; they are gui components. (confirmed)
- Time-limited shapes are not in v1. No primitive budget in v1. (confirmed)
- gizmo does not depend on physics. Physics debug drawing, when it comes, is logic over its own ECS components. (confirmed)

## Purpose
Builds debug and editor geometry as plain CPU data (segments and triangles) once per frame, and hands it to renderer as a DebugList. It owns no GPU state.
NOT GPU drawing, line expansion and depth handling (renderer B51, B52). NOT picking decisions or handle layout policy (editor_viewport). NOT text and overlays (gui and game). NOT the profiler. NOT physics.

## Public API
- DebugDraw: one per app window, owned by the caller and passed by reference (ADR-007). It holds a frame queue, one fixed queue per clock, and its geometry buffers. Buffers keep their capacity across frames.
- Lifetime: Frame, or FixedStep of a Clock&.
- DepthMode: renderer's enum (values Tested and OnTop), declared in the render types header and used as given.
- Shape calls. Each takes a colour (math Color), a tag (uint32_t), a DepthMode, a Lifetime and its parameters (world units, radians):
  - line(from, to)
  - box(Transform3D, size)
  - sphere(center, radius)
  - capsule(Transform3D, radius, height), axis along local Y
  - cone(apex, direction, radius, length, solid)
  - frustum(Transform3D, Projection)
  - axes(Transform3D, length)
  - grid(Transform3D, half_extent, step): lines on the plane of the transform's X and Z axes
  - circle(center, normal, radius) and arc(center, normal, radius, start, end)
  - arrow(from, to, head_length, head_width, solid)
  - plane_square(Transform3D, size, solid)
  - scale_cube(center, size)
- end_frame(): empties the frame queue.
- build(): returns a DebugList (the renderer's type) with every frame shape and every fixed queue that holds shapes, in world space.
- DebugSettings: a config section owned by gizmo, with the key line_width_css.
- Picking uses math's ray_triangle. It is called by editor_viewport, not by gizmo.

## Consumer summary
For agents of editor code and game code that draw debug shapes.
- Create one DebugDraw per window. Add shapes on the loop thread before render; call build() in render; pass the list as the third argument of renderer's submit; then call end_frame() (B2, B3).
- A frame shape is drawn in the frame it was added (B2). A fixed-step shape stays until a later fixed step of its clock adds shapes (B5, B6).
- Every shape call takes a colour. There is no default colour (B7).
- Handles use DepthMode::OnTop (B8). Each triangle keeps its tag for picking (B9, B13).
- Line width is set in DebugSettings, not per call, and applies to the whole list (B11).
- Non-finite, zero-length or zero-size input draws nothing and is reported by check (B4).
- In release builds every call does nothing, and build() returns an empty list (B12).
- Loop thread only (Threading model).

## Threading model
Loop thread only in v1: DebugDraw is not thread-safe. A built DebugList is plain data and may be passed to any thread; building a DebugList off the loop thread is not in v1 (default).

## Behavior rules
- B1: A shape call appends its segments or triangles to the queue of its lifetime. Nothing is drawn before build().
- B2: end_frame() empties the frame queue. A shape added after it belongs to the next frame.
- B3: build() empties no queue. Building twice in one frame gives equal lists.
- B4: A zero-length line, a non-positive radius, size or length, or a non-finite value draws nothing. A non-finite value is also reported with check (group GIZMO).
- B5: A fixed-step shape stays in its clock's queue until a later fixed step of that clock adds a shape.
- B6: The first shape added in a new fixed step of a clock replaces that clock's fixed queue. A new step is detected with eventloop's step_count (eventloop B32). A step that adds nothing keeps the old shapes.
- B7: A colour is a required argument of every shape. gizmo never chooses or changes a colour.
- B8: DepthMode chooses the bucket of every primitive. Renderer draws on-top primitives after depth-tested ones (renderer B51).
- B9: A tag is stored with each primitive and returned unchanged in DebugList. gizmo never reads it.
- B10: build() copies the frame queue and every fixed queue into one DebugList: segments and triangles in insertion order. A fixed queue of a destroyed clock is dropped (eventloop B28).
- B11: DebugList.width_css is read from DebugSettings at build(), and every line of that list has that width. A change applies from the next build().
- B12: With ARF_GIZMO off, every call and end_frame() do nothing, build() returns an empty list, and nothing is allocated.
- B13: Solid cones, solid arrow heads, plane squares and scale cubes add triangles. Every other shape adds segments only. Solid triangles keep the tag of their shape.
- B14: Round shapes use 16 segments per full circle (default). An arc uses ceil(span / (2 pi) x 16) segments, at least one (default).
- B15: A frustum is drawn as 12 edges between the 8 corners given by the inverse of the projection. Math's projection gives OpenGL depth, -1 to 1 (default).
- B16: A grid has lines at multiples of step inside the half extent, on the transform's X and Z plane (default).
- B17: A built DebugList holds copies only. It stays valid until the caller drops it (default).
- B18: Sizes and lengths are world units. gizmo does not scale a shape with camera distance; editor_viewport does (default).

## Design rules
- Geometry is float only in v1, using math's float types (ADR-021) (default).
- DebugList and DepthMode are declared in renderer's types header. gizmo includes only that header from renderer.
- DebugSettings is a section struct owned by gizmo. Key line_width_css: live, numeric, range 0.5 to 8.0 CSS px, default 2.0 (default).
- CMake option ARF_GIZMO: ON in editor and dev builds, OFF in the portal release and desktop release presets (default).
- Check group GIZMO is declared with arf_check_group (ADR-022).
- Types and functions live in arf::gizmo, except DebugList and DepthMode, which are renderer's (ADR-006).
- gizmo makes no GPU call and no renderer call other than using the DebugList and DepthMode types.

## Test strategy
doctest, tests/gizmo_test.cpp (ADR-010). No fakes: the output is plain data, compared directly.
- Frame queue and end_frame (B1, B2); build twice gives equal lists (B3).
- Bad input draws nothing and logs one check each (B4).
- Fixed queue: a step with shapes replaces the queue, a step without shapes keeps it, a destroyed clock drops it. Uses eventloop's FakeLoop (B5, B6, B10).
- Colour and tag are returned unchanged (B7, B9). Depth mode chooses the bucket (B8).
- Width from DebugSettings, applied at the next build (B11).
- Solid shapes add triangles; the others add segments only (B13). A picking test: a ray from the camera hits a handle triangle, and the returned tag is the handle's tag, using math's ray_triangle.
- Segment counts: circle 16, arc formula, frustum 12 (B14, B15).
- A build with ARF_GIZMO off, in a CI job of the release preset, gives an empty list and no check (B12).
Not in doctest: how a line looks on screen, whether the handles feel right to pick.

## Decisions
- Global: ADR-006, ADR-007, ADR-009, ADR-010, ADR-020, ADR-021, ADR-022.
- Module decisions (no ADR): line width is expanded by renderer in device pixels (renderer B52); two depth modes; fixed-step lifetime; release switch is a CMake option; handle layout is in editor_viewport; labels are in gui.
- Depends on (modules/README.md): common, math, clock, eventloop, config, renderer (types only).
- Debug colours pass exposure and the tone curve (renderer B51).
