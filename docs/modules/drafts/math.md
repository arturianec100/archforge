# Module Draft: math

Exploratory pre-contract draft (precedes `docs/modules/math.md`).

- **Identity & placement**
  - **Proposed name**: `math` (alternatives: `linalg`, `geom`, `numerics`)
  - **Roadmap phase(s)**: `P1`
  - **Scope**: Value types for vectors (`vec2`/`vec3`/`vec4`), quaternions, 3x3/4x4 matrices, `Transform` (position, rotation, scale), SIMD-oriented SoA batch compose/interpolation kernels, geometric primitives (rays, AABBs, spheres, planes, frustums), and angle/scalar helpers.
  - **Non-goals / boundaries**:
    - NOT `scene` (which owns previous/current render transform rules, frame interpolation driver, and teleport flag)
    - NOT `tween` (which owns time-driven easing curves and generic reflected property animation)
    - NOT `physics` (Jolt internal math types stay inside `physics`)
  - **Likely dependencies**: `common` (fixed-width types, checks), optional `highway` (for SoA SIMD kernels, per `docs/constraints.md`)
  - **Likely consumers**: `scene`, `ecs`, `renderer`, `render_extract`, `gizmo`, `physics`, `character_controller`, `rigging`, `third_person_camera`, `editor_viewport`, `cooker`

## 1. Typical features (baseline in popular game engines)
- **Linear algebra primitives**
  - `vec2`, `vec3`, `vec4`, `ivec2`/`uvec2` (pixel/grid coordinates), `quat`, `mat3`, `mat4`, `Transform`
    - **Game 1 relevance**: `required`
    - **Web / headless note**: Pure value types, `constexpr`-friendly where possible, identical results in `emcc` and GCC/Clang headless tests.
- **Spatial & intersection primitives**
  - `Ray`, `AABB`, `Sphere`, `Plane`, `Frustum` (6-plane extraction from view-projection, sphere/AABB frustum tests, ray-plane/ray-AABB/ray-sphere)
    - **Game 1 relevance**: `required` (frustum culling, editor picking, third-person camera ray/bounds helpers)
    - **Web / headless note**: Header-only or small `.cpp`, zero platform dependencies; trivially tested in `doctest`.
- **Angle, clamping & scalar utilities**
  - Radians/degrees conversion, `lerp`, `slerp`/`nlerp`, `smoothstep`, `damp` (framerate-independent exponential smoothing), `wrap_angle`, `remap`
    - **Game 1 relevance**: `required` (camera, character rotation, stylized shaders/gameplay)
    - **Web / headless note**: Deterministic `std::cmath` usage; avoid `-ffast-math` breaking `NaN`/`Inf` checks needed by `check`.
- **Batch transform / SIMD kernels**
  - SoA transform composition (parent-to-world matrices) and batch TRS blending (`nlerp` + linear pos/scale)
    - **Game 1 relevance**: `nice-to-have` early, `required` for large instanced scenes / skeletal pose blending
    - **Web / headless note**: Must run on `wasm32` without threads; scalar fallback + optional WASM SIMD128 / Highway path.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Dual quaternions & skinning-friendly rigid transforms**
  - **What it is**: Unit dual quaternions for artifact-free volume-preserving rigid transform blending and screw interpolation.
  - **Where seen**: Character rigging plugins, Maya/Blender skinning middleware, custom animation extensions in Unity/Unreal.
  - **Value vs cost for archforge**: Prevents "candy-wrapper" joint collapse in stylized characters, though linear-blend skinning matrices suffice for low-poly Game 1.
  - **Status**: `defer (keep seam)`
- **Fixed-point / deterministic cross-ISA math layer**
  - **What it is**: Bit-identical integer fixed-point vectors/trig or soft-float approximations across x86_64, ARM64, and WASM32.
  - **Where seen**: Lockstep RTS/fighting game plugins (Unity Photon Quantum / FixedMath).
  - **Value vs cost for archforge**: High ergonomics and performance cost for singleplayer Game 1; only needed if lockstep multiplayer ever replaces server-authoritative MMO seams.
  - **Status**: `out of scope`
- **Geometric algebra / Rotor-based orientations**
  - **What it is**: Cl(3,0,1) projective geometric algebra unifying points, lines, planes, and rigid motions without gimbal or matrix-conversion boilerplate.
  - **Where seen**: Research renderers and niche C++ math libraries (Klein).
  - **Value vs cost for archforge**: Unfamiliar to most contributors and LLM modding agents; quaternion + matrix conventions are far better known.
  - **Status**: `out of scope`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Static coordinate-space tagged types (compile-time frame safety)**
  - **Concept**: Zero-overhead wrapper tags or optional strong-typed helpers (`LocalVec3`, `WorldVec3`, `ViewVec3`, `ClipVec4`) or `UnitVec3` / `Radians` / `Degrees` enforced at module boundaries in debug/reflection.
  - **Why meaningful in this module**: Prevents a huge class of subtle bugs when AI coding agents implement camera, rigging, physics, and rendering from separate single-module packs without seeing each other's `.cpp` files.
  - **Prerequisite / seam needed**: `common` strong types / `check` conventions; reflection support for unwrapping tagged scalars in serialization.
  - **Feasibility**: `cheap experiment`
- **SoA-first batch kernel contract aligned with `ecs` & `scene`**
  - **Concept**: First-class `TransformSoAView` spans (`px, py, pz, rx, ry, rz, rw, sx, sy, sz`) designed as the shared currency between `scene` interpolation, `ecs` hierarchy propagation, `render_extract`, and `rigging` without AoS-to-SoA scatter/gather copies.
  - **Why meaningful in this module**: Single-threaded mobile browser execution (Snapdragon 662) benefits massively from cache-linear WASM SIMD128 batch loops before threads ever exist.
  - **Prerequisite / seam needed**: Alignment/stride conventions agreed with `ecs` and `scene` (and Highway if adopted).
  - **Feasibility**: `needs spike`
- **Contract-checked NaN/denormal & non-orthonormal guards at boundaries**
  - **Concept**: Standardized `is_finite`, `is_normalized`, and `check`-integrated validation helpers embedded into matrix/quat constructors and `Transform` factories in dev builds, stripped cleanly in release WASM (`ARF_STRIP_MESSAGES`).
  - **Why meaningful in this module**: Fits ADR-009 ("never crash, log to editor with exact scene state") so NaN poisoning from a bad asset or script stops at the boundary instead of corrupting the entire render frame.
  - **Prerequisite / seam needed**: `logging` / `check` macro availability or header boundary (if `math` sits below `logging`, validation helpers live in a small companion header or inline `common` check).
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Coordinate system handedness, up/forward axes, and clip-space Z convention**
  - **Question**: What canonical 3D space does the entire engine use (e.g., Right-handed Y-up `-Z` forward vs Left-handed Y-up `+Z` forward, and `[0, 1]` vs `[-1, 1]` NDC depth)?
  - **Candidate options**:
    - Option A: Right-handed, `+Y` up, `-Z` forward, `[0, 1]` NDC depth (matches glTF 2.0 native orientation and Vulkan/WebGPU depth, needs WebGL2 clip adjustment handled inside Diligent/renderer).
    - Option B: Left-handed, `+Y` up, `+Z` forward, `[0, 1]` NDC depth (matches Direct3D/Unity, requires axis flip on every glTF import).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `renderer`, `third_person_camera`, `character_controller`, `physics`, `rigging`, `gizmo`, `editor_viewport`, `cooker`, and every camera/projection/culling/winding test.
    - **Affected artifacts / data**: All cooked meshes, baked normals/tangents, skeleton bind poses, animation clips, JSON/CBOR scene transforms, and HLSL shaders.
    - **Behavioral breakage**: Cross products, quaternion handedness, culling plane signs, triangle winding, and exported glTF assets invert or mirror everywhere.
  - **Containment seam (if any)**: Explicit `world_up()`, `world_forward()`, `world_right()`, and `perspective(...)` / `look_at(...)` projection builders so callers never hand-build projection matrices.
  - **Tentative pick**: Option A (Right-handed, `+Y` up, `-Z` forward, with `perspective` producing `[0, 1]` depth and Diligent handling backend NDC variance), matching glTF without axis conversion in `cooker`.

- **Matrix layout & vector multiplication order (`M * v` vs `v * M`)**
  - **Question**: Are matrices column-major with column-vector post-multiplication (`M * v`) or row-major with row-vector pre-multiplication (`v * M`)?
  - **Candidate options**:
    - Option A: Column-major storage, column vectors (`proj * view * model * pos`), matching GLM/glTF/GLSL conventions.
    - Option B: Row-major storage, row vectors (`pos * model * view * proj`), matching DirectXMath/HLSL default.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: Every transform composition (`parent * child` vs `child * parent`), `renderer` constant buffer uploads, `rigging` skinning palette math, `editor_viewport` gizmo math, and `render_extract`.
    - **Affected artifacts / data**: HLSL shader `mul(M, v)` vs `mul(v, M)` and constant buffer `row_major` annotations across all shaders; cooked inverse bind matrices.
    - **Behavioral breakage**: Silent transposed matrices, wrong hierarchical transforms, and corrupted instancing buffers.
  - **Containment seam (if any)**: `Transform::compose(parent, child)` and GPU `float4x4` pack helpers isolate layout at the shader-upload border, though `mul` order in HLSL and C++ still permeates callers.
  - **Tentative pick**: Option A (column-major storage + `M * v` composition order, with `cooker`/Diligent HLSL compilation configured consistently).

- **`Transform` data layout, precision (`float` vs `double` positions), and non-uniform scale inheritance**
  - **Question**: What fields and scalar precision define `Transform`, and how do parent-child scales compose?
  - **Candidate options**:
    - Option A: `vec3 position` (`float`), `quat rotation` (`float`), `vec3 scale` (`float`), 40 bytes AoS (or 16-byte padded), plus SoA batch views; standard TRS matrix multiplication for hierarchy.
    - Option B: `double` world positions (LWC) from day one, or uniform-only scalar scale (`float scale`).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `scene`, `ecs`, `render_extract`, `rigging`, `physics`, `serialization`, `reflection`, `editor_panels`, `editor_viewport`.
    - **Affected artifacts / data**: Every serialized JSON/CBOR scene, prefab, animation clip, and cooked mesh/skeleton file.
    - **Behavioral breakage**: Moving from `vec3` to scalar scale breaks imported glTF assets with non-uniform scale; moving `float` -> `double` doubles memory bandwidth on mobile WASM and breaks `sizeof` assumptions in GPU upload buffers.
  - **Containment seam (if any)**: Keep `Transform` as a reflected POD struct in `math`; camera-relative rendering (`render_extract` subtracting camera origin before `float` GPU matrices) preserves a future LWC seam without paying `double` storage cost in Game 1.
  - **Tentative pick**: Option A (`float` `vec3` position, `quat` rotation, `vec3` scale, plus SoA batch view types).

- **Euler angle convention & rotation order**
  - **Question**: When converting `quat` <-> Euler angles (for editor inspector, config, and authoring), what axis order (e.g., intrinsic `YXZ` yaw-pitch-roll vs `XYZ`) and units (radians vs degrees) are canonical?
  - **Candidate options**:
    - Option A: Radians in math/runtime APIs; `YXZ` (yaw around Y, pitch around X, roll around Z) for Euler conversions, degrees only in editor/UI display attributes.
    - Option B: Intrinsic `XYZ` everywhere, or degrees in `Transform` serialization.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `third_person_camera`, `character_controller`, `editor_panels` inspector, `editor_viewport`, `scene_loader`, `tween`.
    - **Affected artifacts / data**: Any scene/config/scripted sequence storing Euler angles in JSON.
    - **Behavioral breakage**: Existing authored object orientations rotate onto wrong axes after an order change.
  - **Containment seam (if any)**: Store quaternions in `Transform` and serialized scenes; expose explicit `to_euler_yxz` / `from_euler_yxz` rather than an ambiguous `to_euler`.
  - **Tentative pick**: Option A (store `quat` everywhere in data; radians in `math` API; explicit `YXZ` helper for yaw/pitch/roll).
