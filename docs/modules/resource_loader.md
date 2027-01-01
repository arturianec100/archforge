# Module: resource_loader

Contract only. Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Typical features, all needed: one shared object per ResourceId; dependencies found through ResourceRef; loaders registered per cooked type; hot reload on desktop dev for every type. (confirmed 2026-12-27)
- Loads by ResourceId and by path (`res://...`), in dev and in release. (confirmed 2026-12-27)
- Ownership: a loaded object lives in a slot of this module. ResourceRef holds the slot and counts its holders (ADR-039). There is no separate AssetRef. (confirmed 2026-12-27)
- No memory eviction and no load journal in v1. logging writes human-readable lines only. (confirmed 2026-12-27)
- Time slicing: decode and upload steps run inside `loading.frame_budget_ms` (project settings, default 2 ms in game). The loading screen raises it through the config layer. (confirmed 2026-12-27)
- A shared load is cancelled when every caller waiting for it is gone. (confirmed 2026-12-27)
- A texture with no payload for the target is shown as the renderer placeholder; the caller shows it (materials B18). Other types show nothing and log. At most one log line per ResourceId per run. (confirmed 2026-12-27)
- Loaders are registered per cooked type at startup. Resource classes are loaded by the resource module, not here. (confirmed 2026-12-27)
- A file's type comes from its content: the header `kind` of a cooked file, the root `type` of a Resource file. There is no catalog file. (confirmed 2026-12-27)
- Dependencies are known only after their parent is parsed. No parallel prefetch of dependencies in v1. (confirmed 2026-12-27)
- Dev: Resource files are read from the project folder. Binary sources are read from `binassets/`; their cooked payloads live in `.cache/`. Changed files are reloaded on desktop. (confirmed 2026-12-27)
- Release: payloads come from bundles by ResourceId. Resource files there are CBOR. (confirmed 2026-12-27)
- Web textures are transcoded by texture_transcode in a worker (ADR-042). The loader asks it for a texture and hands the blocks to renderer; it never transcodes itself. (decided 2026-12-31)
- A load error is returned as expected; the caller decides. Load errors are not check failures (ADR-009). (confirmed 2026-12-27)
- Sound and UI-pack types get their loaders when audio and gui are designed. Their formats are not set here. (default 2026-12-27)
- Chunk membership is decided by the cooker from the scene graph, by the chunk rule of bundles.md. The loader asks bundles for the chunk of the scene it loads and reads what the plan gives. (decided 2026-12-31; the rule moved from ADR-036)

## Purpose
The owner of loaded objects and of the way from a name or an id to a file. Reads Resource files through resource, cooked files through resource_formats or renderer. Holds the slots behind ResourceRef, runs the dev hot reload and the dev index, and orders decode and upload steps per frame.
It is NOT the file formats (resource, resource_formats, renderer), NOT archives and downloads (bundles), NOT file access (vfs), NOT the GPU upload itself (renderer, materials), NOT creation of scene entities (scene_loader), NOT the choice of a placeholder (renderer, materials), NOT chunk membership (cooker, ADR-036).

## Public API
- `ResourceLoader`: one per process, created at startup and passed by reference (ADR-007). Dev mode takes the project root. Release mode takes the Manifest and the Bundles of the build. Both take the Target that the app chose from renderer Capabilities.
- `register_cooked<T>(kind, read, finish)`: one call per cooked type at startup: Mesh, Skeleton, Clip, Hull, Texture (resource_formats) and ShaderPackage (renderer). `read` turns the file's bytes into T. `finish` runs on the loop thread inside a time slice, for example a GPU upload; it may be empty.
- `load<T>(ResourceId)` and `load<T>(path)`: each returns `Task<expected<ResourceRef<T>, LoadError>>`. The path must be `res://` with the grammar of ADR-025.
- `ResourceRef<T>`: declared in the resource module (resource.md). Its slot belongs to this module. `get()` returns `std::shared_ptr<const T>`. `id()` returns the ResourceId.
- `subscribe_reload(ResourceId, callback)`: returns a `ReloadSubscription` (RAII). Dev desktop only. In release it never fires.
- `note_saved(path)`: called by the editor after it saves a Resource file or a binary source. Updates that file's entry in the dev index.
- `save_nested_ids(source_path, entries) -> expected<void, ResourceError>`: synchronous; the only write of the cooker into a `.meta`. Replaces the `nested_ids` field and nothing else (B29).
- `scan_project()`: dev only, and only when the editor user asks for it. Creates missing `.meta` files, reads the ids of Resource files, reports duplicate and missing ids, and rewrites the dev index. Returns a report.
- `LoadError` (enum class): NotFound, InvalidPath, WrongType, WrongCategory, NoPayload, RefCycle, Io, Corrupt. The values of ResourceError and FormatError (for example Malformed, MissingId, VersionMismatch, UnknownTag) pass through unchanged.

## Consumer summary
For agents of modules that load resources: materials, scene_loader, shader_gen, gui, the app at startup, the editor.
- Load by ResourceId or by path. For the same resource both give the same object (B3, B4).
- Keep the ResourceRef, not the object. Call `get()` for the moment you need the object; it gives a `shared_ptr<const T>` (B6, ADR-039).
- Two loads of one resource share one object. The object is freed when its last ResourceRef is destroyed; a later load reads the file again (B3, B5).
- Load results arrive as Tasks on the loop thread. Destroying every waiting caller cancels the load (B1, B13).
- A texture with no payload for the target gives NoPayload; the caller shows the placeholder (B12). Other errors are returned and not shown (B11).
- A load of a type that is not registered is a check failure and returns empty (B26). A ResourceRef used after its loader is gone is a check failure (B6).
- Dev hot reload replaces the content of the slot. `get()` gives the new content from the next frame. Use `subscribe_reload` to rebuild what depends on it (B17, B18).
- Decode and upload steps run in slices of `loading.frame_budget_ms`. A long step is not cut (B16).

## Threading model
All calls, ResourceRef copies and destructions, reloads and callbacks run on the loop thread. On desktop, archive reads run on the io thread inside bundles; their results return to the loop thread. The dev watcher polls on the loop thread (B19). Agrees with docs/constraints.md (first games are single-threaded).

## Behavior rules
- B1: Every load returns a Task. Its result arrives on the loop thread.
- B2: A path must start with `res://` and match the grammar of ADR-025. Otherwise the result is InvalidPath, and no lookup is made. Lookup is case-sensitive.
- B3: Loads of one resource that are in flight or alive share one read and one object. Each caller gets its own ResourceRef.
- B4: A load by path gives the object of the ResourceId that the path names.
- B5: A slot is freed when its last ResourceRef is destroyed, and not before. Freeing an object releases its ResourceRef fields, so the objects they hold are freed too.
- B6: Copying a ResourceRef adds one holder; destroying it removes one. A ResourceRef used after its ResourceLoader is destroyed is a check failure, and the call returns empty.
- B7: A load of T compares the file's kind (cooked) or tag (Resource) with T. A different type gives WrongType, and nothing is returned.
- B8: A path load finds the file in dev through the project folder. A binary source's id comes from its `.meta`; a Resource file's id comes from its root. In release, the path is looked up in the names of the Manifest (B23).
- B9: An id load finds the file in dev through the index (B21). In release it asks bundles for the id, naming the chunk of the scene whose load asked for it (B28). Not found gives NotFound.
- B10: The id that a file carries must equal the id it was found under. A mismatch gives Malformed, and the log names the file, since the index is stale.
- B11: Load failures are logged at warn level through `logging`, once per ResourceId per run. For a texture with no payload: `warn: texture "<name>" (ResourceId <hex13>): no payload for target <target>; placeholder used`. For other failures: `warn: <type> "<name>" (ResourceId <hex13>): load failed: <reason>`. `<name>` is the path, or the hex id when no path is known. A hot reload of the same id resets its line.
- B12: A texture with no payload for the target gives NoPayload. This module creates no placeholder (renderer B38, materials B18).
- B13: When every caller waiting for an in-flight load is destroyed, the load is cancelled: its slot is freed and its result is dropped. If vfs or bundles cannot cancel a read that has started, the read completes and its result is dropped (verify in vfs.md).
- B14: After its object is parsed, each ResourceRef field of that object starts its own load. The owner's Task completes when all of them are resolved (resource B8). A failed dependency fails the owner with the same error, in a `.res`. In a `.scn`, a failed dependency is skipped with a warning and kept (resource B21); the owner completes.
- B15: A load that would close a cycle of ResourceRef edges between loaded or pending objects fails with RefCycle. Nothing is returned.
- B16: `frame()` runs queued steps (one parse, or one finish call per step) until `loading.frame_budget_ms` is used up, measured with clock. A step is never cut: a step longer than the budget runs once, and the next step waits for the next frame. The loader registers its own turn hook at creation.
- B17: Dev desktop: when a file changes, it is read again and replaces the content of its slot at the next frame start. `get()` gives the new object from then on; copies already held stay valid. Subscribers are called once, after the swap, on the loop thread.
- B18: If a changed file cannot be read or parsed, the old content stays. The failure is logged (B11). The next change is read again.
- B19: Dev desktop: changes are found by polling the modification times of loaded files every `loading.watch_interval_ms` (default 500 ms). Release builds have no watcher, and `subscribe_reload` never fires.
- B20: Dev: a binary source without `.meta` gets a new `.meta` with a new ResourceId and default import settings, with one warning, the first time a path load or `scan_project` finds it. An id load never creates a `.meta`.
- B21: Dev index: `.cache/index.json`, one entry per resource. It is read when the loader is created. `scan_project` rebuilds it; `note_saved` updates one entry. If the index is missing, path loads still work; id loads give NotFound, and one log line asks for a project scan.
- B22: `scan_project` runs only when the editor user asks for it. The game never scans. A duplicate id found by a scan is reported. Loads of that id give Malformed until one copy is changed or removed.
- B23: Release: a path is looked up in the names of the Manifest (the path without its scheme, mapped to a ResourceId). The loader never reads a chunk itself; it asks bundles.
- B24: Release: a Resource file is read from bundles as CBOR, and a cooked file as its payload bytes. Both go to their reader: resource, or the function registered with `register_cooked`.
- B25: A Resource file with no `id` in its root gives MissingId (resource B19 of the old numbering; B23 of resource.md covers the invalid-range case), logged under B11.
- B26: A type that is not registered is not loaded. Loading it is a check failure, and the call returns empty.
- B27: Errors of this module are never check failures, except the two cases named in B6 and B26 (ADR-009).
- B28: A release load names the chunk of the scene whose load asked for it: the scene's base name (bundles, chunk rule). A load that is not part of a scene names no chunk, and bundles then uses the rule of its B9 (decided 2026-12-31).
- B29: `save_nested_ids` changes only the `nested_ids` field of a `.meta`. Every other field, including fields this build does not know, is kept as it is. The file is written in one call (ADR-026). A `.meta` that does not parse gives Malformed and nothing is written (decided 2027-01-02; ADR-038 exception).

## Design rules
- Slot: holds the ResourceId, a generation, a state (Loading, Ready, Failed), the holder count, the type key (32-bit stable id, ADR-028) and the content as `std::shared_ptr<const void>`. A ResourceRef holds the slot index, the generation and a pointer to the ResourceSlots interface (resource.md). A stale generation reads as empty.
- Edges: each resolved ResourceRef from one slot to another adds an edge. The edge is removed when the ResourceRef is destroyed or its owner is freed. The edges are used for RefCycle (B15).
- No raw pointer to loaded content is returned. `get()` returns `std::shared_ptr<const T>`.
- Dev index file `.cache/index.json`: JSON, one entry per resource: `{"id": <ResourceId>, "path": "<res:// path>", "kind": "<name>"}` for a cooked type, or `"tag": "<tag>"` for a Resource class. Read and written only by this module (ADR-032).
- `.meta` file: JSON with `"id"` and the import settings of its source (ADR-038). This module reads it and creates it; the editor writes the settings, and the cooker writes only `nested_ids` through save_nested_ids.
- Dev cooked payloads are in `.cache/`, named by the ResourceId in hex (13 digits), with no extension (ADR-036).
- Config keys in project settings: `loading.frame_budget_ms` (numeric, default 2) and `loading.watch_interval_ms` (numeric, default 500).
- Cooked types registered by this module's callers: Mesh, Skeleton, Clip, Hull, Texture (resource_formats) and ShaderPackage (renderer). Resource classes are registered by the resource module.
- Release cooked reads: bundles returns the bytes of the entry: decompressed for zstd entries (bundles B15), as stored for KTX2 entries (bundles B28). Web texture blocks are read from the cache written by texture_transcode (bundles B29), not from the ZIP. Q-029 is closed (ADR-042).
- Web paths read no PNG at run time and no native cooked payload: web textures arrive as blocks from texture_transcode (ADR-042). Q-028 is closed.

## User messages
None.

## Test strategy
doctest, `tests/resource_loader_test.cpp` (ADR-010). Fakes: `MemoryVfs` with a fixture project (Resource files, binary sources, `.meta` files, `.cache/`); a fake bundles reader with an in-memory plan and entries, which completes on FakeLoop turns; a fake clock; FakeLoop; a logging sink that records lines. Fixture types: one Resource class with a ResourceRef field, and one cooked fake type with fake read and finish functions.
- Two loads of one id share one object (B3). A load by path gives the same object (B4).
- The last ResourceRef destroyed frees the slot; the next load reads the file again (B5). Freeing a parent frees the objects it holds (B5).
- Copying and destroying a ResourceRef change the holder count (B6). A ResourceRef used after the loader is destroyed is a check failure and returns empty (B6).
- Cancellation: with two callers, one destroyed leaves the other with the object (B13). With both destroyed before completion, the read is dropped and the slot freed (B13).
- A type mismatch gives WrongType (B7). An unregistered type is a check failure (B26).
- Path grammar: a path without `res://`, and a path with the wrong case, give InvalidPath or NotFound as specified (B2).
- An id that is not in the index gives NotFound (B9). A file whose root id differs from its index entry gives Malformed (B10).
- Log: a texture with no payload logs the exact line once, for repeated loads (B11, B12). A failing load logs once. A hot reload resets the line (B11).
- Dependencies: a parent with two ResourceRef fields loads both, and completes after both (B14). A failing child fails a `.res` parent; in a `.scn` parent the child is skipped and the parent completes (B14).
- RefCycle: A refers to B and B refers to A. The load gives RefCycle and returns nothing (B15).
- Slices: with a 2 ms budget and steps of 1 ms, the fake clock runs one step per frame. A 5 ms step runs once, in one frame (B16).
- Hot reload: a changed file replaces the content at the next frame. An old copy from `get()` stays valid. The subscriber is called once (B17). A broken file keeps the old content and logs once (B18). Release has no watcher (B19).
- Dev `.meta`: a binary source without `.meta` gets one, with a new id and one warning. A second load does not warn again (B20).
- Index: id loads give NotFound before `scan_project` and work after it (B21). `note_saved` updates one entry. A duplicate id gives Malformed (B22). The scan writes `.cache/index.json` (B21).
- Release: a path is looked up in the names; a missing name gives NotFound (B23). A CBOR Resource is read from the fake bundles (B24). A Resource file with no `id` gives MissingId (B25).
- Results arrive on the loop thread, after FakeLoop turns (B1).
- B29: save_nested_ids keeps an unknown field and every other field; a second write of the same entries gives the same bytes; a malformed `.meta` gives Malformed and the file is unchanged.
- Open gap: whether vfs can cancel a started read is not in the brief (B13).

## Decisions
- Global ADRs followed: ADR-003 (ownership of loaded resources is set by ADR-039), ADR-007, ADR-009, ADR-010, ADR-025, ADR-026, ADR-028, ADR-032, ADR-035, ADR-036, ADR-037, ADR-038, ADR-039, ADR-040, ADR-042.
- Module decisions, 2026-12-27 (no ADR): the slot table with holder counts; no eviction; `get()` returns `shared_ptr<const T>`; RefCycle detected with an edge graph; the dev index and `.meta` formats; polling watcher every 500 ms; the log-once rule; the cancellation rule; time slices from `loading.frame_budget_ms`; no placeholder in the loader; the target chosen by the app.
- Module decisions, 2026-12-30 (no ADR; Q-040 A): in a `.scn`, a failed reference is skipped and kept (B14).
- Module decision, 2027-01-02 (no ADR; ADR-038 exception): save_nested_ids (B29) is the only write of the cooker into a `.meta`.
- Closed: Q-028 and Q-029 (ADR-042). No open questions in this module.
