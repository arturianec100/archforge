# Module Draft: resource_formats

Exploratory pre-contract draft (precedes `docs/modules/resource_formats.md`).

- **Identity & placement**
  - **Proposed name**: `resource_formats` (alternatives: `cooked_formats`, `binary_assets`, `asset_codecs`)
  - **Roadmap phase(s)**: `P4`
  - **Scope**: Engine-native binary runtime schemas, headers, validation, and zero-exception decoders for cooked meshes, skeletons, animation clips, textures, and collision hulls, shared identically between offline `cooker` and runtime `resource_loader`.
  - **Non-goals / boundaries**:
    - NOT `vfs` (operates strictly on in-memory `std::span<const uint8_t>` byte buffers; performs no file/fetch IO)
    - NOT `cooker` (does not import glTF, invoke `meshoptimizer` baking/LOD generation, or compress textures offline)
    - NOT `serialization` (uses compact fixed-endian binary layouts tuned for fast zero-parse/minimal-copy GPU/physics upload, rather than reflection-driven JSON/CBOR)
  - **Likely dependencies**: `common` (`AssetId`, `expected`, fixed-width types), `math`, `meshoptimizer` (only vertex/index buffer decode if compressed at rest), optional `Jolt` header dependency if cooked collision blobs use Jolt binary stream (see Costly changes)
  - **Likely consumers**: `cooker` (writer), `resource_loader` (reader), `renderer`, `rigging`, `physics`

## 1. Typical features (baseline in popular game engines)
- **Versioned binary file header & section table**
  - Common magic bytes, format kind enum, schema version, endianness marker (little-endian), checksum/flags, and offset/size directory
    - **Game 1 relevance**: `required` (Phase 4 cooked pipeline)
    - **Web / headless note**: Must validate bounds cleanly (`expected<..., FormatError>`, never `memcpy` past span end or crash on truncated browser downloads, per ADR-009).
- **Cooked mesh format (LODs, submeshes, quantized/compressed vertices)**
  - Submesh material slot IDs, bounding AABB/sphere, LOD levels, interleaved or split vertex streams, quantized attributes (16-bit SNORM normals/tangents/UVs), `meshoptimizer` encoded vertex/index buffers
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 4)
    - **Web / headless note**: Decoding `meshoptimizer` compressed buffers in WASM trades tiny CPU time for dramatic CDN download savings toward the 5–20 MB budget.
- **Cooked texture format**
  - Dimensions, mip chain offsets, format enum (`RGBA8`, `BC7`, `ASTC_4x4`, `ETC2`, or BasisU/KTX2 payload), sRGB/linear flag, wrap/filter hints
    - **Game 1 relevance**: `required`
    - **Web / headless note**: Mobile WebGL2 (Adreno 610) supports ETC2/ASTC depending on browser/driver, whereas desktop Vulkan uses BC7—transcodable BasisU/KTX2 or tier-selected variants are crucial!
- **Cooked skeleton, animation clip & collision hull formats**
  - Bone hierarchy/inverse bind matrices, quantized keyframe tracks (pos/rot/scale), and triangle mesh / convex hull / heightfield collision geometry
    - **Game 1 relevance**: `required` (Phase 6 Jolt + Phase 7 skeletal animation)
    - **Web / headless note**: Decoded headlessly in `doctest` without GPU or SDL window.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Zero-copy in-place memory-mapped / span-backed headers (`BufferView`)**
  - **What it is**: Designing cooked payload sections with strict alignment padding so decoded `MeshView` / `ClipView` structs point directly into the loaded `ByteBuffer` without per-vertex `std::vector` copies.
  - **Where seen**: FlatBuffers/Cap'n Proto asset pipelines, Frostbite/Unreal bulk-data headers.
  - **Value vs cost for archforge**: Cuts peak WASM heap usage in half during mesh/animation loading on low-RAM mobile browsers, with modest complexity for `cooker` alignment padding.
  - **Status**: `prototype spike`
- **Progressive mip/LOD streaming split (header + LOD0 tail)**
  - **What it is**: Separating the low-res mesh LOD / base mips from high-res LOD0/high mips into distinct byte spans or sub-resources so a scene renders immediately while crisp detail streams in.
  - **Where seen**: Unreal Nanite/Texture Streaming, glTF progressive delivery extensions.
  - **Value vs cost for archforge**: Useful for big open worlds, unnecessary for stylized low-poly Game 1 where split `bundles` per level already handle download budgets.
  - **Status**: `defer (keep seam)`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Built-in fuzz/truncation-safe bounds reader (`SpanReader`) verified across every asset kind**
  - **Concept**: Every decoder reads solely through a bounds-checked little-endian `SpanReader` (no raw pointer casts or unaligned UB); a single parameterized `doctest` property test feeds truncated/corrupted byte prefixes of real cooker outputs and asserts zero crashes, zero leaks, and clean `FormatError` returns.
  - **Why meaningful in this module**: Browser downloads and IndexedDB entries can corrupt or truncate; ADR-009 forbids crashes/exceptions, and WASM unaligned accesses or OOB reads cause hard `RuntimeError: memory access out of bounds` traps.
  - **Prerequisite / seam needed**: `common` `expected` + small `SpanReader` utility.
  - **Feasibility**: `cheap experiment`
- **Self-describing debug metadata footer (stripped in release)**
  - **Concept**: Optional trailing debug section containing source glTF path, cooker timestamp, vertex/VRAM footprint stats, and material slot names—skipped automatically at runtime unless dev/editor tools inspect it.
  - **Why meaningful in this module**: Lets `editor_panels` and `telemetry` display meaningful asset names and optimization diagnostics without shipping strings inside release `.bundle` downloads.
  - **Prerequisite / seam needed**: Section table in cooked file header + `cooker` release strip flag.
  - **Feasibility**: `cheap experiment`
- **GPU-tier dual-payload texture envelope**
  - **Concept**: Single logical `TextureAsset` container storing either a lightweight Basis Universal / UASTC/ETC1S payload or explicit WebGL2-safe fallback mips, exposing exact capability-driven decode paths to `renderer` without separate asset IDs per GPU family.
  - **Why meaningful in this module**: Solves the notorious WebGL2 mobile texture compatibility matrix (Adreno ETC2 vs desktop BC7 vs Safari/iOS PVRTC/ASTC) behind one `AssetId`.
  - **Prerequisite / seam needed**: BasisU/KTX2 choice and `renderer` tier capability query.
  - **Feasibility**: `needs spike`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Binary container framing & versioning policy across cooked formats**
  - **Question**: How are all engine binary resource files framed (shared `ArfResourceHeader` with magic, resource type, format version, content hash, and section table vs per-type ad-hoc binary structs)?
  - **Candidate options**:
    - Option A: Shared 24–32 byte `ArfResourceHeader` (`magic`, `ResourceKind`, `format_version`, `flags`, `payload_size`, `crc/hash`) + uniform little-endian `SpanReader` decoders.
    - Option B: Bespoke headerless structs per resource type (`MeshHeader`, `AnimHeader` with no shared envelope).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker`, `resource_loader`, `renderer`, `rigging`, `physics`, `bundles` validation tools.
    - **Affected artifacts / data**: Every pre-cooked `.mesh`, `.tex`, `.skel`, `.anim`, `.hull` file in repositories, CI fixtures, and browser `cache://`.
    - **Behavioral breakage**: Without a shared header/version tag, old cached assets or mismatched bundle versions silently misinterpret bytes instead of failing cleanly via `FormatError`.
  - **Containment seam (if any)**: Single shared `ResourceHeader` parser in `resource_formats` used before dispatching to kind-specific decoders.
  - **Tentative pick**: Option A (shared versioned little-endian header + bounds-checked `SpanReader` decoders).

- **Vertex format & `meshoptimizer` decompression responsibility**
  - **Question**: Are cooked meshes stored with `meshoptimizer` vertex/index compression (decoded at runtime by `resource_formats`) and fixed quantized vertex attribute encodings, or raw uncompressed GPU buffers?
  - **Candidate options**:
    - Option A: Compact quantized vertex attributes (16-bit normalized pos/UV/normal/tangent or octahedral normals) + `meshoptimizer` compression decoded into canonical `renderer` vertex layout at load time.
    - Option B: Uncompressed `float32` vertices dumped straight to GPU.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker`, `resource_formats`, `renderer` (input layout descriptors & vertex shaders!), `rigging` (skinning attributes), `CMake` (`meshoptimizer` runtime dependency).
    - **Affected artifacts / data**: Every cooked mesh asset and every HLSL vertex shader (`INPUT` struct types / dequantization math).
    - **Behavioral breakage**: Uncompressed `float32` meshes can blow mobile download and VRAM budgets; changing attribute packing later breaks all vertex shaders and cooked meshes simultaneously.
  - **Containment seam (if any)**: Define a small `VertexStreamDesc` table in `resource_formats` shared with `renderer`'s PSO input-layout builder.
  - **Tentative pick**: Option A (quantized vertex formats + `meshoptimizer` buffer decode inside `resource_formats`).

- **Collision hull representation (Jolt binary serialized shape vs engine-neutral cooked mesh/convex data)**
  - **Question**: Should cooked collision files store Jolt's native `SaveBinaryState` stream or engine-owned triangle/convex vertex/index arrays that `physics` feeds into Jolt at load time?
  - **Candidate options**:
    - Option A: Engine-owned compact cooked geometry (quantized triangles/material IDs + convex hull vertex sets) decoded into `physics` to build `JPH::MeshShapeSettings` / `ConvexHullShapeSettings`.
    - Option B: Raw Jolt `SaveBinaryState` binary blobs generated in `cooker`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker` (must link Jolt if Option B), `resource_formats` (couples to Jolt submodule!), `physics`, `editor_viewport` debug hull preview.
    - **Affected artifacts / data**: Every cooked `.hull` asset breaks whenever Jolt upgrades its internal binary format version!
    - **Behavioral breakage**: Linking Jolt into `resource_formats` violates clean module boundaries and ties asset compatibility directly to Jolt submodule commits.
  - **Containment seam (if any)**: Store engine-owned convex/triangle hull arrays in `resource_formats` (tiny BVH/triangle soup), optionally keeping an optional Jolt-versioned cache key in `cache://` later if load CPU becomes measurable.
  - **Tentative pick**: Option A (engine-neutral cooked triangle/convex hull payload so `resource_formats` stays independent of Jolt).

- **Texture compression & transcoding strategy (KTX2/BasisU vs raw RGBA/PNG/WebP)**
  - **Question**: What canonical cooked texture format supports both desktop Vulkan/D3D and mobile WebGL2 within the 5–20 MB download budget?
  - **Candidate options**:
    - Option A: KTX2 + Basis Universal (transcodes cleanly to ETC2/ASTC on mobile WebGL2, BC7 on desktop, RGBA8 fallback), or WebP/RGBA8 for tiny stylized palettes + KTX2 for detailed maps.
    - Option B: Platform-specific pre-compressed `.bundle` variants per GPU vendor.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker`, `resource_formats`, `renderer` (compressed format upload + mip creation), `CMake` WASM binary size (BasisU transcoder adds ~150–300 KB WASM).
    - **Affected artifacts / data**: All cooked textures and portal build/CDN deployment pipeline.
    - **Behavioral breakage**: Platform-specific texture bundles require multi-variant portal builds or runtime feature detection before downloading bundles; uncompressed RGBA8 explodes GPU memory and download size.
  - **Containment seam (if any)**: Support `RawRGBA8`, `WebP/PNG` (optional), and `BasisKTX2` variants behind `CookedTextureDesc` enum so Game 1 can validate BasisU WASM size in a Phase 4 spike without rewriting `renderer`.
  - **Tentative pick**: Option A (`CookedTexture` supporting `KTX2/BasisU` + `RGBA8` behind a single format enum, validated via early Phase 4 size spike).
