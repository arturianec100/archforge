# Module Draft: serialization

Exploratory pre-contract draft (precedes `docs/modules/serialization.md`).

- **Identity & placement**
  - **Proposed name**: `serialization` (alternatives: `codec`, `serde`, `archive_codec`)
  - **Roadmap phase(s)**: `P2`
  - **Scope**: Reflection-driven encoding and decoding between C++ types and structured formats — JSON (dev and release) and CBOR (release) — with identical semantics, `expected`-based error diagnostics, and schema versioning/migration hooks.
  - **Non-goals / boundaries**:
    - NOT `vfs` (operates on byte spans/buffers/writers; does not open paths or talk to IndexedDB/fetch)
    - NOT `resource_formats` (does not define packed GPU mesh/vertex/texture binary layouts)
    - NOT `reflection` (consumes `TypeDesc`/`AnyRef`; does not store type metadata)
  - **Likely dependencies**: `common`, `logging`, `reflection`, plus JSON/CBOR parser/writer libraries (to be registered in `docs/libs/`)
  - **Likely consumers**: `config`, `scene_loader`, `savegame`, `cooker`, `resource_loader`, `editor_state`, `telemetry`

## 1. Typical features (baseline in popular game engines)
- **JSON text serialization (human-readable & diffable)**
  - Deterministic key ordering, pretty-printing for authored scenes/configs, compact mode when needed, clear line/path parse errors
    - **Game 1 relevance**: `required`
    - **Web / headless note**: No exceptions (`-fno-exceptions`); parsers must return `expected<T, ParseError>` cleanly; deterministic output tested in `doctest`.
- **Binary CBOR serialization (compact & fast)**
  - Reflection-driven CBOR encoder/decoder preserving identical semantics to JSON (round-trip parity tests)
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 2 exit: JSON <-> CBOR round-trip)
    - **Web / headless note**: Small parser footprint in WASM; CBOR avoids float-parsing overhead on low-end mobile CPUs (Snapdragon 662) during scene/config loads.
- **Versioning & migration hooks**
  - Schema version tags on root/typed documents plus registered per-version migration callbacks (either DOM/AST level or typed upgrade hooks)
    - **Game 1 relevance**: `required` (`savegame` and `scene_loader` longevity)
    - **Web / headless note**: Purely in-memory transform; easily covered by headless unit tests with old fixture payloads.
- **Default-elision & sparse diffs**
  - Optional skip-default writing so scenes/prefabs store only fields differing from type defaults (smaller diffs and smaller browser payloads)
    - **Game 1 relevance**: `nice-to-have` (very helpful for readable JSON scenes and prefabs)
    - **Web / headless note**: Reduces JSON/CBOR size across VFS and browser downloads.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **JSON-to-CBOR zero-copy structural equivalence & deterministic hashing**
  - **What it is**: Canonical serialization mode (RFC 8949 deterministic CBOR) producing identical byte hashes across GCC, Clang, and Emscripten for the same logical object.
  - **Where seen**: Content-addressable asset caches and deterministic network snapshot plugins.
  - **Value vs cost for archforge**: Enables `cooker` incremental rebuild caching and `doctest` golden round-trip verification with simple hash/byte comparisons.
  - **Status**: `prototype spike`
- **Bi-directional JSON Pointer / diagnostic path tracking on decode failure**
  - **What it is**: Reporting exact failing path (`"/entities/12/components/Transform/scale/2"`) plus expected vs actual token on malformed JSON/CBOR.
  - **Where seen**: Rust `serde_path_to_error`, high-end data validation plugins.
  - **Value vs cost for archforge**: Priceless when humans, `cooker`, or LLMs edit JSON scenes/mods and make a typo—maps directly to ADR-009 error logging.
  - **Status**: `prototype spike`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Universal dual-format contract tests (auto-generated JSON <-> CBOR equivalence)**
  - **Concept**: Any reflected type registered in tests can be fuzzed/tested through a single helper `assert_serde_parity(val)` verifying `decode_json(encode_json(v)) == v == decode_cbor(encode_cbor(v)) == decode_cbor(transcode(encode_json(v)))`.
  - **Why meaningful in this module**: Guarantees `cooker`'s JSON->CBOR conversion (Phase 4) never silently changes data types (e.g., `int64` vs `double`, empty array vs `null`, float rounding) before shipping to browser.
  - **Prerequisite / seam needed**: `reflection` equality or field-wise comparison + `doctest`.
  - **Feasibility**: `cheap experiment`
- **Mod/patch-safe graceful partial recovery mode**
  - **Concept**: Controlled decode policy for scenes/configs/mods: unknown fields trigger a warning log + ignore (forward compat) or collect into an unused-fields bag for round-trip preservation in the editor, rather than aborting the whole load.
  - **Why meaningful in this module**: Aligns with ADR-009 (never lose scene state) and planned LLM-written mods (tolerating minor extra fields or version skew cleanly).
  - **Prerequisite / seam needed**: `logging` integration and optional `UnknownFieldBag` policy in `DecodeOptions`.
  - **Feasibility**: `cheap experiment`
- **Streaming pull/push codec sharing one visitor for both JSON and CBOR**
  - **Concept**: A single `ArchiveWriter` / `ArchiveReader` visitor interface implemented by both JSON and CBOR backends, allowing `cooker` to transcode JSON->CBOR without instantiating full C++ domain objects for editor-only or unknown components.
  - **Why meaningful in this module**: Keeps release WASM smaller (no duplicated reflection traversal logic per format) and avoids allocating intermediate DOM trees on constrained mobile memory.
  - **Prerequisite / seam needed**: Clean `ArchiveValue` / visitor interface decoupled from concrete JSON/CBOR libraries.
  - **Feasibility**: `needs spike`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Format-level type fidelity & JSON/CBOR parity contract**
  - **Question**: How do C++ numeric widths (`int32`, `uint64`, `float`, `double`), `Handle`/`AssetId`, byte blobs, and `std::optional` map identically across JSON and CBOR?
  - **Candidate options**:
    - Option A: Schema-driven decoding guided by `reflection::TypeDesc`: JSON numbers/hex-strings decode into the exact reflected C++ integer/float width; CBOR uses standard CBOR integers/floats/byte-strings; `AssetId` serializes canonically as string/UUID or typed uint64 wrapper in both.
    - Option B: Untyped intermediate `JsonValue` DOM with `double` for all numbers (JavaScript-style) before binding to C++.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker` JSON-to-CBOR step, `scene_loader`, `savegame`, `config`, `reflection` adapters.
    - **Affected artifacts / data**: All authored JSON scenes, prefabs, configs, and cooked CBOR binaries.
    - **Behavioral breakage**: `double`-only intermediate DOM silently corrupts 64-bit `AssetId` or `uint64_t` flags above 2^53!
  - **Containment seam (if any)**: Always pass `TypeDesc` / target slot into `deserialize`, never rely on untyped `double`-lossy JSON DOM for 64-bit IDs.
  - **Tentative pick**: Option A (type-directed serialization/deserialization preserving exact 64-bit `AssetId` and integer widths identically in JSON and CBOR).

- **Wire representation of polymorphic types, `std::variant`, and `AssetId`/entity references**
  - **Question**: How are open/polymorphic types (like `ecs` components, `Event` kinds, or `std::variant` fields) and cross-object references encoded in JSON/CBOR?
  - **Candidate options**:
    - Option A: Tagged object wrapper (`{"type": "Name", "data": {...}}` or CBOR map with `"$type"` key) + explicit `AssetId` / local scene `EntityUid` value types.
    - Option B: Positional tuple arrays (`["Name", [...]]`) or implicit C++ enum indices.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `scene_loader`, `savegame`, `editor_state` clipboard/undo payloads, `cooker` manifest/configs, and modding schemas.
    - **Affected artifacts / data**: Every saved scene, prefab, and `user://` player save becomes incompatible if the polymorphic envelope changes.
    - **Behavioral breakage**: Positional/integer tags break whenever types are added or reordered; incompatible with human/LLM-editable JSON scenes.
  - **Containment seam (if any)**: Version envelope at document root (`"$schema_version": N`) plus dedicated `serialize_asset_ref` / `serialize_entity_ref` contextual hooks.
  - **Tentative pick**: Option A (canonical string type-name tagging in JSON and CBOR, with contextual reference table support for `scene_loader`).

- **Schema versioning & migration granularity**
  - **Question**: Is schema versioning tracked per top-level document only, or also per individual component/sub-struct?
  - **Candidate options**:
    - Option A: Top-level document `version` + optional per-type `type_version` for independently evolving structs (e.g., `SaveProfile` and `PhysicsBodyComponent`), migrated via a `MigrationContext` DOM/tree hook before typed decode.
    - Option B: Top-level integer version only with ad-hoc manual JSON string/object patching per loader.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `savegame`, `scene_loader`, `config`, `cooker`.
    - **Affected artifacts / data**: Every existing save file in players' browser IndexedDB (`user://`) and every scene file in `res://`!
    - **Behavioral breakage**: Changing a single shared struct (like `Transform` or `CharacterStats`) without per-type versioning forces bumping every scene and save format simultaneously.
  - **Containment seam (if any)**: Include a lightweight structured tree representation (`SerValue`) solely for pre-decode migration transforms so migrations do not depend directly on a third-party JSON library type.
  - **Tentative pick**: Option A (root version + optional per-type version hooks operating over an engine-owned `SerValue` migration view).

- **Error handling & allocation contract (`-fno-exceptions` + wasm budget)**
  - **Question**: Does deserialization return `expected<T, SerError>` / `expected<void, SerError>` with no exceptions, and can callers reuse scratch buffers?
  - **Candidate options**:
    - Option A: `expected<void, SerError>` (into caller-provided `T&` or `std::vector<uint8_t>` output buffer) with zero exceptions, matching ADR-009.
    - Option B: Return-by-value allocating new strings/vectors on every encode/decode call.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `savegame`, `scene_loader`, `config`, `telemetry`, `cooker`.
    - **Affected artifacts / data**: None on disk.
    - **Behavioral breakage**: Signature mismatch across all caller `Task` coroutines and hot-path frame/telemetry encoders.
  - **Containment seam (if any)**: Provide buffer-reusing `encode_into(vec, ...)` core functions and thin convenience overloads.
  - **Tentative pick**: Option A (`expected`-returning API with reusable output buffer support and zero exceptions).
