# Module Draft: rigging

Exploratory pre-contract draft (precedes `docs/modules/rigging.md`).

- **Identity & placement**
  - **Proposed name**: `rigging` (alternatives: `animation`, `skeletal_anim`, `anim`)
  - **Roadmap phase(s)**: `P7`
  - **Scope**: Skeletal clip playback, hierarchical pose evaluation, crossfade/blend trees, simple animation state machine, GPU skinning matrix palette computation, optional root-motion delta extraction, and animation timeline events.
  - **Non-goals / boundaries**:
    - NOT `tween` (does not interpolate arbitrary reflected floats/colors on UI or materials)
    - NOT `renderer` (does not bind vertex buffers or upload skinning UBOs directly; outputs final bone matrix spans for `render_extract` / `renderer`)
    - NOT `resource_formats` or `cooker` (consumes cooked `Skeleton` and `AnimationClip` assets loaded via `resource_loader`)
  - **Likely dependencies**: `common`, `math`, `clock`, `logging`, `eventloop`, `reflection`, `resource_formats`, `resource_loader`, `ecs`, optional `gizmo` (bone skeleton debug draw)
  - **Likely consumers**: `render_extract`, `game_framework`, `character_controller` (optional root motion), `audio` (via emitted footstep/timeline events), `editor_panels` (preview/clip inspector)

## 1. Typical features (baseline in popular game engines)
- **Skeleton & animation clip playback**
  - Sample TRS tracks (`vec3` pos, `quat` rot, `vec3` scale) at time `t` on `simulation_clock()` (or `Clock&`), looping/clamping/speed scaling, producing local pose -> model-space palette -> skinning matrices (`model_pose * inverse_bind`)
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 7 exit demo: animated character walking)
    - **Web / headless note**: Pure CPU math using `math` SoA / quaternion `nlerp` kernels; runs identically in headless `doctest` without GPU!
- **Crossfading, layered blending & 1D/2D blend spaces**
  - Smooth crossfade between active clips, 1D blend tree (Idle <-> Walk <-> Run driven by character speed), optional upper-body/additive mask
    - **Game 1 relevance**: `required` (Phase 7 exit: blended walk/run/idle)
    - **Web / headless note**: Keep pose scratch allocations in reusable arena/vector buffers (zero per-frame heap allocs on mobile WASM).
- **Simple animation state machine & timeline events**
  - Named states (`Idle`, `Run`, `Jump`, `Fall`), parameter-driven transitions with exit times/fade durations, and timeline event markers (e.g., `"footstep_left"`, `"attack_hit"`) firing reliably when playback crosses event timestamps
    - **Game 1 relevance**: `required` (footstep audio sync in Phase 7 exit demo)
    - **Web / headless note**: Deterministic event firing even when `dt` jumps across multiple loops or clamps via `max_frame_dt`.
- **Bone attachment sockets (`BoneSocket` -> `ecs` child transform)**
  - Exposes world/local transforms of named joints (hand, head, back) so weapons, shields, or VFX attach cleanly to animated bones
    - **Game 1 relevance**: `required` (third-person hero gear/tools)
    - **Web / headless note**: Synced after pose evaluation before `render_extract`.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Two-bone IK / Foot placement & Look-At procedural layer**
  - **What it is**: Analytical 2-bone IK solver for planting feet on uneven slopes/stairs and upper-body/head look-at aim constraints applied on top of sampled clip poses.
  - **Where seen**: Unreal Control Rig / Two-Bone IK, Unity Animation Rigging package, Godot `SkeletonIK3D`.
  - **Value vs cost for archforge**: Looks fantastic on stylized third-person characters climbing slopes; analytical 2-bone IK is ~50 lines of math and fits naturally as a post-blend pose pass if Game 1 needs it.
  - **Status**: `defer (keep seam)` (design `PoseBuffer` pass pipeline so procedural IK hooks fit cleanly post-blend)
- **Compressed curve / ACL-style spline keyframe compression**
  - **What it is**: Advanced variable-rate quantized spline compression reducing animation clip download sizes by 3–5x compared to uniform sampled keyframes.
  - **Where seen**: Animation Compression Library (ACL) plugin in Unreal/Unity.
  - **Value vs cost for archforge**: Worth evaluating in Phase 12 only if animation clips become a noticeable slice of the 5–20 MB brotli download budget (simple 16-bit quat quantization in `resource_formats` usually gets 80% of the win cheaply).
  - **Status**: `defer (keep seam)`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Offscreen culling-aware pose evaluation with exact timeline-event catchup**
  - **Concept**: When a rigged character is outside all active camera frustums (or far away, updated at half-rate), `rigging` skips expensive bone matrix math & skinning palette output, *while still advancing its clock and firing exact timeline events* (or running exact event sweep when it re-enters view)—unlike naive LOD culling that silently drops gameplay hit/footstep/end-of-anim events!
  - **Why meaningful in this module**: Saves major CPU on Snapdragon 662 in scenes with many animated NPCs/props while guaranteeing gameplay state machines never hang waiting for an `"anim_finished"` event on an offscreen entity.
  - **Prerequisite / seam needed**: Visibility feedback flag from `render_extract` + separated `advance_state_and_events(dt)` vs `evaluate_skinning_matrices()`.
  - **Feasibility**: `cheap experiment`
- **Deterministic headless clip-event & blend-seam test harness**
  - **Concept**: `doctest` helpers verifying exact frame-independent event firing across `dt` steps (`10 x 0.016s` vs `1 x 0.16s` fires the same events once, even across loop wraps) and bounded pose quaternion normalization across multi-clip blends.
  - **Why meaningful in this module**: Prevents insidious audio/gameplay bugs ("footstep fires twice or skips on 30fps mobile").
  - **Prerequisite / seam needed**: `clock` / `eventloop::FakeLoop` + procedural in-memory test `AnimationClip` fixtures.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **GPU skinning matrix format & max-bone shader contract**
  - **Question**: How are bone skinning palettes formatted and bound in GPU vertex shaders across WebGL2 (low tier) and WebGPU/Vulkan (high tier)?
  - **Candidate options**:
    - Option A: Compact `mat3x4` (3 x `vec4` rows per bone, affine skinning without projection row) in a UBO/buffer capped at e.g. 64 or 128 bones for low-tier WebGL2 (4 influences max per vertex, `uint8x4` joint indices + `unorm8x4` weights).
    - Option B: Full `mat4x4` per bone or texture-based bone palettes (`RGBA32F` vertex texture fetch, which breaks or requires extensions on some older mobile WebGL2 paths).
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker` (vertex weight quantization & bone limit splitting), `resource_formats` (mesh vertex stream + skeleton layout), `renderer` (shader UBO layout & PSO), `render_extract`, `rigging`.
    - **Affected artifacts / data**: Every skinned `.mesh`, `.skel`, and skinned HLSL vertex shader!
    - **Behavioral breakage**: Exceeding WebGL2's guaranteed `MAX_VERTEX_UNIFORM_VECTORS` (often 256 `vec4`s = 64 `mat4`s vs 85 `mat3x4`s!) causes silent shader compile failures on Adreno 610!
  - **Containment seam (if any)**: Fix `kMaxBonesPerMesh` (e.g. `64` bones, `4` weights/vertex) and `mat3x4` packing in a tiny shared `rigging` / `resource_formats` / `renderer` constant contract.
  - **Tentative pick**: Option A (`mat3x4` row-packed bone matrices, max 64 bones per skinned draw, 4 quantized bone weights per vertex — safely inside WebGL2 UBO guarantees).

- **Local vs model-space pose evaluation & `BoneSocket` timing**
  - **Question**: When during the frame are skeleton poses evaluated (`on_fixed` vs `on_frame` after `scene` transform interpolation), and how do attached `ecs` child entities (`BoneSocket`) receive updated bone transforms?
  - **Candidate options**:
    - Option A: Advance state machine / timeline events on `simulation_clock()` (`on_frame` with `clock::dt()`, or `on_fixed` if root-motion physics-coupled), evaluate final smooth pose once per render frame in a dedicated `RiggingEval` phase *before* `render_extract` (so `BoneSocket` world transforms and skinning palettes match the character's interpolated render transform!).
    - Option B: Evaluate skinning poses inside `on_fixed` and keep separate previous/current bone poses to interpolate per bone.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `ecs` phase ordering, `scene`, `render_extract`, `character_controller`, `game_framework` (sockets).
    - **Affected artifacts / data**: Memory budget (interpolating two bone palettes doubles pose memory per character!).
    - **Behavioral breakage**: Evaluating bone sockets out of phase causes attached swords/hats to visibly lag one frame behind the character's hand!
  - **Containment seam (if any)**: Split `step_anim_state(dt)` (advances clip time & emits events) from `evaluate_pose_and_sockets()` (runs once per rendered frame right before `render_extract`).
  - **Tentative pick**: Option A (continuous clip clock advance + single per-frame pose evaluation + socket sync right before `render_extract`).

- **Animation state machine authoring representation (code-configured vs serialized graph asset)**
  - **Question**: Is the animation state machine authored as a serialized asset (`AnimGraph` JSON/CBOR edited in editor) or configured via a lightweight reflected/C++ builder API in `game_framework`?
  - **Candidate options**:
    - Option A: Data-reflected `AnimStateMachineDesc` struct (can be constructed cleanly in C++ *and* serialized to JSON/CBOR via `serialization`), separating runtime `AnimInstance` state from immutable shared `AnimGraph` definition.
    - Option B: Hardcoded C++ switch statements or complex visual node-graph runtime only.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker`, `resource_loader`, `editor_panels`, `game_framework`, `scene_loader`.
    - **Affected artifacts / data**: Character prefabs and animation controller config files.
    - **Behavioral breakage**: Hardcoded C++ logic prevents sharing/previewing animations cleanly in the editor; heavy node-graph tools blow Phase 7/10 scope.
  - **Containment seam (if any)**: Make `AnimGraph` a lightweight reflected struct of states, blend spaces, and transitions that works both inline in C++ and as a JSON/CBOR resource.
  - **Tentative pick**: Option A (lightweight reflected `AnimGraph` struct usable directly in code or serialized as data).
