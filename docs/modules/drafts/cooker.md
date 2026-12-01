# Module Draft: cooker

Exploratory pre-contract draft (precedes `docs/modules/cooker.md`).

- **Identity & placement**
  - **Proposed name**: `cooker` (alternatives: `asset_cooker`, `importer`, `pipeline_cli`)
  - **Roadmap phase(s)**: `P4` (also feeds `P3` shaders and `P12` bundle splitting)
  - **Scope**: Desktop-only offline CLI and library that imports source assets (glTF/glb via `cgltf`/`tinygltf`, PNG/TGA textures, HLSL shaders, JSON configs/scenes), optimizes and encodes them (`meshoptimizer` vertex cache/overdraw, quantization, LODs, collision hulls, texture compression, JSON->CBOR transcoding, HLSL->GLSL/WGSL/SPIR-V translation), tracks dependencies, and runs incremental cooks and split `bundles` packing.
  - **Non-goals / boundaries**:
    - NOT `resource_loader` (never ships in runtime or `wasm32` builds; performs no runtime VFS async loading)
    - NOT `resource_formats` (consumes `resource_formats` schemas/encoders to emit binary files; does not redefine runtime decoder layouts)
    - NOT `editor_panels` (exposes callable library hooks so `editor_state` can trigger re-cooks, not GUI widgets)
  - **Likely dependencies**: `common`, `math`, `logging`, `reflection`, `serialization`, `resource_formats`, `cgltf`/`tinygltf`, `meshoptimizer`, texture compressor / shader translator tools (desktop-only third-party libs)
  - **Likely consumers**: CI asset build step, developer CLI workflow, `editor_state` (live asset re-cook on desktop), `bundles` / `resource_loader` (consume cooked outputs and catalogs)

## 1. Typical features (baseline in popular game engines)
- **glTF 2.0 / GLB scene & model import**
  - Extract meshes, submeshes, vertex attributes, materials, textures, skeletons, skin weights, animation clips, and node sub-scene prefabs
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 4)
    - **Web / headless note**: Desktop-only (`#ifdef` / separate CMake target); tested headlessly in `doctest` on small fixture `.gltf`/`.glb` assets without GPU.
- **Mesh optimization & LOD/collision generation (`meshoptimizer`)**
  - Indexing/remapping, vertex cache + overdraw + vertex fetch optimization, attribute quantization/compression, optional LOD chains, and triangle/convex collision extraction
    - **Game 1 relevance**: `required` (download size and Adreno 610 vertex throughput)
    - **Web / headless note**: Produces compact payloads consumed by `resource_formats` on `wasm32`.
- **Shader translation & JSON->CBOR transcoding**
  - Offline HLSL -> GLSL ES 3.00 (WebGL2) / WGSL (WebGPU) / SPIR-V (Vulkan) compilation + reflection of uniform blocks; JSON scenes/configs -> release CBOR
    - **Game 1 relevance**: `required` (`docs/constraints.md`: shaders written in HLSL and translated offline)
    - **Web / headless note**: Keeps heavy shader compilers (`DXC`/`glslang`/`SPIRV-Cross`/`Naga`) completely out of the runtime WASM binary!
- **Incremental build graph & dependency tracking**
  - Content-hash + tool-version + cook-settings cache (`cook_cache.db`) skipping unchanged assets and re-cooking dependents when a shared `.hlsli` or texture changes
    - **Game 1 relevance**: `required` (fast iterative dev loop & editor re-cook)
    - **Web / headless note**: Pure CLI/library test coverage via temp directories in `doctest`.
- **Release `bundles` packer & asset-log splitter**
  - Packs cooked assets into split chunks (`intro`, `level1`, ...) guided by runtime asset-load logs from `resource_loader`/`telemetry`, writing `AssetCatalog` and `BundleManifest`
    - **Game 1 relevance**: `required` (Phase 12 portal readiness)
    - **Web / headless note**: Measures exact post-brotli chunk sizes against `docs/constraints.md` 5/10/15/20 MB grades!

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Automated mobile budget gatekeeper (CI asset lints)**
  - **What it is**: Configurable cook-time budget rules (max triangles per LOD, max texture dimensions on low tier, max shader ALU/texture-sample estimates, max `intro.bundle` brotli size) failing or warning in CI before bloated content ever lands in a level.
  - **Where seen**: AAA studio asset validators and custom Unity `AssetPostprocessor` CI gates.
  - **Value vs cost for archforge**: Directly protects Nokia 5.4 FPS and 5–20 MB portal budgets automatically as content scales in Phase 13; very cheap to add inside `cooker`.
  - **Status**: `prototype spike`
- **Shader variant pruning from observed scene/material usage**
  - **What it is**: Analyzing cooked materials and preset configurations to emit only shader keyword permutations actually referenced by the project rather than 2^N combinatorial explosions.
  - **Where seen**: Unreal Shader Pipeline Cache / Unity `IPreprocessShaders` stripping plugins.
  - **Value vs cost for archforge**: Prevents multi-megabyte shader bloat inside `intro.bundle` and avoids WebGL2 startup shader-compile jank.
  - **Status**: `prototype spike`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Closed-loop asset-log-to-bundle optimizer (`cooker split`)**
  - **Concept**: Directly ingests recorded dev/CI runtime load timelines (`telemetry` / `resource_loader` traces from automated playthroughs of intro -> level 1 -> level 2), solves greedy bin-packing/topological dependency grouping, and emits optimal split `bundles` + flags assets accidentally touched synchronously during boot.
  - **Why meaningful in this module**: Most engines require manual addressables/chunk tagging (which constantly drifts out of date); automated trace-driven splitting makes `docs/constraints.md`'s split-archive plan zero-maintenance.
  - **Prerequisite / seam needed**: `resource_loader` causality load log format + `bundles` manifest emitter.
  - **Feasibility**: `cheap experiment`
- **Round-trip cooker-to-runtime verification test generator**
  - **Concept**: Automatically invokes `resource_formats` runtime decoders + `serialization` CBOR validators immediately after writing each cooked artifact inside the cooker library, guaranteeing every output file passes runtime bounds validation before hitting disk.
  - **Why meaningful in this module**: Catches cooker/runtime format skew the instant a schema changes, rather than days later in a browser failure.
  - **Prerequisite / seam needed**: `cooker` shares `resource_formats` directly.
  - **Feasibility**: `cheap experiment`
- **LLM-friendly declarative asset recipe sidecars (`.import.json`)**
  - **Concept**: Every raw source asset has a small, schema-validated JSON recipe file (LOD ratios, collision type `none | convex | trimesh`, texture tier policy, toon/outline flags) with clean defaults so human artists and AI agents can inspect or batch-edit import settings in plain text without binary `.uasset` lock-in.
  - **Why meaningful in this module**: Keeps Git diffs human-readable and lets AI assistants tune asset budgets cleanly across whole directories.
  - **Prerequisite / seam needed**: `reflection` + `serialization` JSON schema.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **`AssetId` allocation & persistence strategy (UUID `.import` sidecars vs path hashes)**
  - **Question**: How are stable `AssetId`s (`common`) assigned and preserved when source assets (`.glb`, `.png`) are moved, renamed, or re-imported?
  - **Candidate options**:
    - Option A: Persistent UUID/64-bit ID stored in lightweight `.meta`/`.import.json` sidecar files alongside source assets (supporting multiple derived sub-assets per `.glb` via deterministic sub-key hash `hash(source_uuid, subasset_name)`), mapped to runtime `res://` cooked paths in `AssetCatalog`.
    - Option B: Pure hash of the source relative file path (`hash("models/tree.glb#Mesh0")`).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker`, `resource_loader`, `editor_panels` (asset browser/move/rename), `scene_loader`, `common`.
    - **Affected artifacts / data**: Every authored JSON scene, prefab, material file, and `savegame` referencing `AssetId` breaks whenever any file or folder is reorganized if Option B is chosen; switching between A and B later invalidates all existing scene references!
    - **Behavioral breakage**: File moves silently orphan scene references without sidecar UUIDs.
  - **Containment seam (if any)**: Keep `AssetCatalog` lookup strictly by `AssetId`, and support optional human-readable debug path hints in JSON scenes during dev that `cooker` resolves/verifies.
  - **Tentative pick**: Option A (`.import.json` sidecar UUIDs + deterministic sub-asset IDs for meshes/clips/materials inside a glTF).

- **glTF import granularity (flattened scene prefab vs per-subasset split)**
  - **Question**: Does cooking a `.glb` produce one opaque monolithic model blob, or separate cooked `Mesh`, `Material`, `Texture`, `Skeleton`, `AnimationClip`, `CollisionHull`, and generated `Prefab` scene assets?
  - **Candidate options**:
    - Option A: Split glTF into reusable typed cooked resources (`Mesh`, `Material`, `Texture`, `Skeleton`, `AnimationClip`, `CollisionHull`) plus an optional generated sub-scene `Prefab` tying nodes and components together.
    - Option B: Single monolithic `.model` file combining meshes, skeleton, animations, and materials.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `resource_formats`, `resource_loader`, `scene_loader`, `renderer`, `rigging`, `physics`, `editor_panels`, `bundles`.
    - **Affected artifacts / data**: Every cooked file, material override workflow in `editor_panels`, and bundle split layout (you cannot put shared textures/animations into a shared bundle if they are fused inside per-character monoliths!).
    - **Behavioral breakage**: Monoliths prevent deduplicating shared textures/animations across props and break `bundles` cross-level asset sharing.
  - **Containment seam (if any)**: Emit normalized separate typed assets + one optional `.prefab` scene JSON linking them by `AssetId`.
  - **Tentative pick**: Option A (decomposed typed assets + optional generated prefab).

- **Deterministic cook output & incremental cache invalidation keys**
  - **Question**: Must cooking the same inputs on two developer machines or CI produce bit-identical `.bundle` and cooked asset outputs?
  - **Candidate options**:
    - Option A: Strictly deterministic cooking (no wall-clock timestamps inside binary payloads, sorted map iteration, fixed floating-point serialization, explicit tool-version hash in cache only).
    - Option B: Non-deterministic iteration/timestamps embedded in cooked headers.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker`, `serialization`, `bundles`, CI caching & `telemetry` size tracking.
    - **Affected artifacts / data**: Every `.bundle` hash (`level1.<hash8>.bundle`) and browser `cache://` invalidation!
    - **Behavioral breakage**: Non-deterministic cooks bust browser IndexedDB caches and CDN caches on every CI build even for untouched levels!
  - **Containment seam (if any)**: Isolate cook timestamps/source paths solely to an optional external build report, never inside cooked runtime payloads or `bundles` hashes.
  - **Tentative pick**: Option A (bit-deterministic cooked outputs and bundle hashes).

- **Offline shader pipeline contract (HLSL authoring subset + reflection metadata)**
  - **Question**: What HLSL dialect, semantic conventions, and uniform binding rules must shaders follow so offline translation cleanly targets WebGL2 GLSL ES 3.00, WebGPU WGSL, and Vulkan SPIR-V?
  - **Candidate options**:
    - Option A: Restricted HLSL SM5/6 subset enforced by `cooker` validator (explicit register spaces per bind frequency, no WebGL2-incompatible compute/RW buffers in low-tier shaders), emitting compiled targets + reflection JSON/CBOR per shader variant.
    - Option B: Unconstrained arbitrary HLSL or hand-written separate GLSL/WGSL/HLSL shaders.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `renderer`, `cooker`, `resource_formats`.
    - **Affected artifacts / data**: Every `.hlsl` shader file in the engine and game!
    - **Behavioral breakage**: Unsupported WebGL2 features discovered late force rewriting shader libraries and material layouts across all stylized effects.
  - **Containment seam (if any)**: Enforce low-tier WebGL2 compilation in `cooker` for every shader by default, flagging high-tier-only shaders explicitly.
  - **Tentative pick**: Option A (WebGL2-safe HLSL subset validated at cook time with reflection binding emission).
