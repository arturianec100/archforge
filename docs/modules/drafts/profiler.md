# Module Draft: profiler

Exploratory pre-contract draft (precedes `docs/modules/profiler.md`).

- **Identity & placement**
  - **Proposed name**: `profiler` (alternatives: `frame_stats`, `perf`)
  - **Roadmap phase(s)**: `P3` (first frame statistics), `P8` (budget target). The roadmap file is not in the brief; check before the contract.
  - **Scope**: CPU zones and counters per frame, a history of recent frames, export of a capture to a file, and a data feed for an editor profiler panel and an in-game overlay.
  - **Non-goals / boundaries**:
    - NOT `telemetry` (crash reports and budget counters sent off the device)
    - NOT `diagnostics` (stack trace text)
    - NOT `renderer` (renderer fills `FrameStats`; profiler only reads them)
    - NOT the panel UI (`editor_panels`, `rml_ui`); profiler provides data only
  - **Likely dependencies**: `common`, `clock`, `logging`, `renderer`, `serialization`, `vfs`
  - **Likely consumers**: `editor_panels`, `gizmo` (overlay), `editor_viewport`, `telemetry`

## 1. Typical features (baseline in popular game engines)
- **Frame timeline with CPU zones**
  - Named zones with begin and end per frame, nesting, time per zone in milliseconds.
    - **Game 1 relevance**: `required`
    - **Web / headless note**: zones read `clock`; tests use the clock fake, so times are exact.
- **Counters and gauges**
  - Draw calls, instanced batches, triangles and passes from renderer `FrameStats`; user counters.
    - **Game 1 relevance**: `required`
    - **Web / headless note**: counters only; no GPU timing (F4).
- **History ring buffer**
  - The last N frames (N from config), for graphs.
    - **Game 1 relevance**: `required`
    - **Web / headless note**: fixed memory, no allocation per frame.
- **Capture export**
  - Write the history to a versioned CBOR file in `cache://`, or in `user://` on request.
    - **Game 1 relevance**: `nice-to-have`
    - **Web / headless note**: on web the export is a download, not a file on disk.
- **In-game overlay feed**
  - Numbers for a debug overlay drawn by `gizmo`.
    - **Game 1 relevance**: `nice-to-have`
    - **Web / headless note**: the overlay is off in release builds by default.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **GPU timeline per pass**
  - **What it is**: timer queries around each render pass, shown as a timeline.
  - **Where seen**: Unreal Insights, RenderDoc, Nsight.
  - **Value vs cost for archforge**: WebGL2 timer queries are unreliable (verify); F4 says GPU timers are not needed in v1.
  - **Status**: `defer (keep seam)`
- **Memory by resource type**
  - **What it is**: bytes of buffers and textures per kind, from renderer resource sizes.
  - **Value vs cost for archforge**: finds texture memory on a 4 GB-class phone; cheap if renderer exposes sizes.
  - **Status**: `prototype spike`
- **Automatic budget verdicts**
  - **What it is**: compare zones with the budgets in constraints.md and report pass or fail.
  - **Value vs cost for archforge**: duplicates `telemetry`; keep it there.
  - **Status**: `out of scope`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Capture diff between backends**
  - **Concept**: two captures of the same scene (Compatibility and Advanced) compared zone by zone and counter by counter, with the image comparison result from renderer B23 attached.
  - **Why meaningful in this module**: F5 accepts that command lists differ between backends (indirect draw, GPU culling). The diff shows where, and by how much.
  - **Prerequisite / seam needed**: a fixed capture schema; the image result from renderer B23.
  - **Feasibility**: `cheap experiment`
- **Frame budget as a test**
  - **Concept**: a doctest or a tool fails when a scripted scene exceeds a zone budget read from config, using the clock fake.
  - **Why meaningful in this module**: catches CPU cost regressions without a device or a window.
  - **Prerequisite / seam needed**: clock fake; a config key for budgets.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
- **Zone recording API**
  - **Question**: how a zone is declared in code.
  - **Candidate options**:
    - Option A: a macro that creates a static id per zone; no string on the hot path.
    - Option B: a function that takes a name string at each call.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: every module that records zones.
    - **Affected artifacts / data**: none on disk.
    - **Behavioral breakage**: none directly; the cost is in every call site.
  - **Containment seam (if any)**: one macro name in the profiler header.
  - **Tentative pick**: Option A (no strings on hot paths, as in the other modules).
- **Capture file format**
  - **Question**: versioned CBOR file root, or an own binary format.
  - **Candidate options**:
    - Option A: CBOR through serialization, with a version in the file root (ADR-027).
    - Option B: own binary format.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: editor panel and any tool that reads captures.
    - **Affected artifacts / data**: saved captures.
    - **Behavioral breakage**: old captures unreadable if the format changes without a version.
  - **Containment seam (if any)**: the capture root carries a version.
  - **Tentative pick**: Option A.
- **Thread model of zones**
  - **Question**: one buffer (loop thread only) or one buffer per thread.
  - **Candidate options**:
    - Option A: loop thread only now; per-thread buffers when multithreading starts.
    - Option B: per-thread buffers now.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: zone recording and the merge at frame end.
    - **Affected artifacts / data**: none.
    - **Behavioral breakage**: zone order and totals within a frame.
  - **Containment seam (if any)**: the zone record stores its thread index from day one.
  - **Tentative pick**: Option A (first games are single-threaded, constraints.md).
