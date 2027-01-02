# Module: math

Contract only. Headers and .cpp files are written from this doc.

## Requirements (from the human)
- Behaves like Godot 4.8 in names and results, except where a Behavior rule says otherwise. (confirmed)
- One template over the scalar type T, instantiated for float and double. Float aliases have no suffix, double aliases have suffix d. No decimal type. No dependence on real_t or REAL_T_IS_DOUBLE. (confirmed)
- Batch SIMD kernels and a Highway template are not part of this module before the first game. (confirmed)
- Floating point runs with -ffast-math in every build, tests included (ADR-020). Mobile browser speed is the main target. (confirmed)
- NaN, infinite and non-orthonormal inputs at boundaries are logged and replaced by a safe value. Checks are in groups MATH_HOT (operation results) and MATH_REST (factories and inputs), ADR-022. (confirmed)
- Ray-AABB and ray-sphere intersections use bvh (thirdparty/bvh) for both float and double. (confirmed)
- Euler angles: order is explicit, default YXZ, as in Godot. (confirmed)
- No exotic features. Coordinate-space names are suffixes of variables and fields, not types (ADR-021). (confirmed)
- Projection is in math with Godot's API and OpenGL depth. Device depth range, Y flip and reversed-Z are renderer work. (confirmed)
- Picking: editor handles are picked with a ray-triangle test, in float and double (confirmed 2027-01-02).

## Purpose
Value types and functions for CPU game code: vectors, quaternions, bases, transforms, projections, boxes, planes, rectangles and linear colors, with the Godot 4.8 API.
Not in this module: render state and interpolation (scene), time curves (tween), physics bodies (physics), GPU buffer layouts and device depth conversion (renderer), batch SIMD kernels (later).

## Public API
Types live in arf (ADR-006). Free functions live in arf::math.
- vector2<T>, vector3<T>, vector4<T>: structs with public fields x, y, z, w and Godot method names (normalized, length_squared, dot, cross, lerp, distance_to, ...). Aliases: Vector2, Vector3, Vector4 (float); Vector2d, Vector3d, Vector4d (double). Integer versions: Vector2i, Vector3i, Vector4i (int32_t).
- quaternion<T>: x, y, z, w, Hamilton convention. Aliases Quaternion, Quaterniond.
- basis<T>: three columns x, y, z (vector3<T>), with Godot's meaning of the columns. Euler conversion takes an EulerOrder. Aliases Basis, Basisd.
- transform3d<T>: basis and origin. Aliases Transform3D, Transform3Dd. Transform2D, Rect2 and Rect2i for 2D and screen coordinates (float or int32_t as in Godot).
- projection<T>: 4x4 matrix with Godot's builders (perspective, orthogonal, frustum) and get_projection_planes. Depth follows OpenGL (B9). Aliases Projection, Projectiond.
- aabb<T> and plane<T> (aliases AABB, Plane, and the d versions).
- Color: linear float RGBA, with srgb_to_linear and linear_to_srgb. Float only (default).
- Free functions in arf::math: lerp, slerp, damp, smoothstep, wrap_angle, remap, and the rest of Godot's utilities (the full list follows the Godot headers).
- Picking test: `ray_triangle(origin, direction, a, b, c)` returns the distance along direction of the first hit, or empty (B14). Used by editor_viewport on gizmo geometry.

## Consumer summary
- Use Vector3 for float data and Vector3d for double data. The same rule holds for every type with a d alias.
- Angles are radians. Euler conversions take an EulerOrder; the default is EulerOrder::Yxz (B5, B8).
- a * b applies b first. q * v rotates v. transform * point applies the basis, then the origin (B6, B7).
- Transform3D is basis and origin (D2). A TRS view is a conversion, not storage (ADR-023).
- Projection gives OpenGL depth, -1 to 1. The renderer converts it to the device range (B9).
- A factory given NaN or infinite input logs through check and returns an identity value (B1).
- normalized() of a zero vector returns zero (B4).
- An intersection test with no hit returns empty and logs nothing (B11).
- ray_triangle returns the distance of the first hit, both faces counting, or empty (B14).
- Functions allocate no memory and touch no global state (B13). Any thread may call them.
- Free functions (lerp, slerp, damp, ...) are in arf::math (D6).

## Threading model
Value types and functions are pure. Any thread may call them, because no function writes shared state. The module creates no threads (constraints.md).

## Behavior rules
- B1: A factory that builds a value from raw numbers (component constructors, from_euler, Transform3D from raw floats) checks each input is finite (ARF_CHECK_IN, group MATH_REST). If not, it logs and returns the identity value (zero for vectors).
- B2: A factory that needs an orthonormal basis (Quaternion from Basis) checks it within MATH_EPSILON (ARF_CHECK_IN, group MATH_REST). If not, it logs and returns the identity quaternion. Godot 4.8 returns the same identity value.
- B3: Public operations check their result for finiteness with ARF_CHECK_IN(MATH_HOT, ...). A failed check logs and the result is returned unchanged. MATH_HOT is off in release presets, so no check runs and nothing is logged there.
- B4: normalized() of a zero-length vector returns the zero vector and logs nothing (checked against Godot 4.8 source: normalize() calls zero() when length_squared is 0). A non-finite vector is caught by B3 and normalizes to zero.
- B5: Every angle in every function and field is in radians.
- B6: For Quaternion, Basis and Projection, a * b applies b first. q * v rotates v. basis * v equals q * v for the quaternion of that basis.
- B7: Transform3D a * b is the transform that applies b first, then a. transform * point applies the basis, then the origin.
- B8: Euler conversion takes an EulerOrder. The default is EulerOrder::Yxz (Godot 4.8 default).
- B9: Projection builders produce depth in -1..1 (OpenGL). They read no device data. Device depth range, Y flip and reversed-Z belong to the renderer.
- B10: get_projection_planes returns six planes in the order NEAR, FAR, LEFT, TOP, RIGHT, BOTTOM (Godot 4.8 source, checked 2026-12-13). Normals are negated, so a point inside the frustum has distance_to <= 0.
- B11: Intersection tests (ray-AABB, ray-sphere, ray-plane, AABB-plane, AABB against the six planes of a Projection) return empty (std::optional) or false when there is no hit, as in Godot. They log nothing.
- B12: srgb_to_linear and linear_to_srgb use the Godot 4.8 sRGB curve: decode threshold 0.04045, encode threshold 0.0031308, linear slope 12.92, offset 0.055, exponent 2.4 (checked 2026-12-13). Values outside 0..1 are kept, not clamped.
- B13: Functions allocate no memory and touch no global state.
- B14: ray_triangle returns the distance t >= 0 such that origin + t * direction lies on the triangle, or empty. Both faces count. A ray parallel to the triangle's plane, a degenerate triangle and a hit behind the origin give empty. It logs nothing (default).

## Design rules
- D1: Vector, Quaternion, Basis, Transform3D, Projection, AABB, Plane, Rect, Color are structs with public fields and default member initializers. Factories are static member functions with Godot names.
- D2: Basis stores its three columns x, y, z. Transform3D stores basis and origin. There is no build option for the layout (ADR-023).
- D3: Templates are snake_case (vector3<T>); the float and double aliases are PascalCase with suffix d for double (ADR-021).
- D4: Integer vectors use int32_t (engine/common/numtypes.h). No other integer type in this module.
- D5: One comparison tolerance constant, MATH_EPSILON, equal to Godot's CMP_EPSILON (1e-5, checked against Godot 4.8 source).
- D6: Free functions live in arf::math. Types live in arf.
- D7: No SIMD intrinsics and no Highway headers in this module.
- D8: bvh (thirdparty/bvh/src, header-only) is used for ray-AABB and ray-sphere intersection, for float and double alike. Conversion between vector3<T> and bvh's Vec<T, 3> happens only in .cpp files. No bvh type appears in a public header. Other intersection tests are module code. bvh is compiled under the same flags as the module (ADR-020).
- D9: Ray has no type, as in Godot. Intersection functions take an origin and a direction.
- D10: Enum values are PascalCase (EulerOrder::Yxz). Their meaning follows Godot.
- D11: Color stores linear values. There is no implicit conversion between Vector4 and Color.
- D12: No type or function depends on physics, renderer or scene. No type depends on real_t.

## Test strategy
- Unit tests with doctest in tests/math_test.cpp. No window, no GPU, no VFS. Behavior rules B1 to B3 use the RecordBuffer sink of logging.
- Golden tables from Godot 4.8: the test agent writes small GDScript programs, runs them with Godot 4.8, and pastes the values into the tests. The top of the test file names the Godot version, the date and the script. Tolerance: relative 1e-5, absolute 1e-6 near zero (default).
- Invariants: normalize gives unit length; quaternion to basis to euler round-trips for every EulerOrder; q * v equals basis * v (B6); composition order (B6, B7); Transform3D inverse times transform is identity.
- Each test runs for float and for double. Comparisons use tolerance, not bits: bvh and fast-math may differ in the last place.
- Guard tests: each group on and off needs a build with that define set (ADR-022); the checks are compile-time, so one run cannot toggle them. A build with MATH_HOT 0 shows B3 logs nothing. A NaN input is caught in the fast-math build (ADR-020). If the NaN test fails in any preset, ADR-020 is reviewed.
- Tests build with the same flags as the code, in every preset (ADR-020).
- ray_triangle: a hit, a miss, a ray parallel to the plane, a back-face hit and a degenerate triangle (B14), each for float and double.

- Fakes: none. The RecordBuffer sink comes from logging.
- Fakes: none. The RecordBuffer sink comes from logging.

## Decisions
- Global: ADR-006 (namespaces), ADR-009 (check), ADR-012 (integer types), ADR-020 (floating-point flags), ADR-021 (math conventions), ADR-022 (check groups), ADR-023 (Transform3D layout).
- Closed: Q-019 (by ADR-023).

