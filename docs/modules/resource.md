# Module: resource

Contract only. Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Any class derived from Resource and registered in reflection can be saved to and loaded from a file. The engine does the serialization; user code writes none. (confirmed 2026-12-27, ADR-037)
- All reflected fields are saved, inherited ones included. Annotations (ADR-016) give editor hints and limits. (confirmed)
- A file stores only the fields that differ from the class default. (confirmed)
- A nested resource is stored in its file under a local id; the same object referenced twice is stored once. Other resources are referenced by AssetId and loaded before the referring object is returned. (confirmed)
- Raw pointers and handles are not fields of a Resource class. (confirmed)
- Each type has a stable tag given at registration. Renaming the C++ class does not change files. (confirmed)
- Source files are JSON. The extension gives the category: `.res` for resources, `.scn` for scenes. The type is read from the file content, never from the extension. (confirmed 2026-12-27)
- Versions are per type (ADR-027). The game refuses another version; the editor migrates. (confirmed)
- Resource classes: MaterialDef, MaterialInstance, MaterialSchema, GeneratedTextureRecipe, GeneratedTexture, scenes and prefabs. Not Resource: ECS components, cooked binary formats (resource_formats, ShaderPackage), Handle and GPU objects, runtime state, PNG results of GeneratedTexture. (confirmed 2026-12-27)
- A reference to another asset in a file is its AssetId, written as a plain number, with no wrapper and no path (ADR-036). (confirmed 2026-12-27, human review)

## Purpose
One generic file format for every saved class, one load path with references, and one default rule for what a file stores. Owns the Resource base class and tag registration.
It is NOT the field list and value kinds (reflection), NOT the JSON and CBOR codecs (serialization), NOT file access (vfs), NOT the decision which assets are in memory (resource_loader), NOT scene entities (ecs, scene, scene_loader), NOT cooked binary formats (resource_formats, renderer).

## Public API
- `Resource`: base class with no reflected fields and a virtual destructor.
- `register_resource<T>(tag, version)`: called once from the .cpp of the class at startup. Records the tag and the version, registers the class and its base in entt::meta, and checks at compile time that each reflected field has an allowed kind (Design rules).
- `std::shared_ptr<T>` field, where T derives from Resource: a nested resource.
- `ResourceRef<T>`: a field holding an AssetId and the expected class. Before loading it holds only the AssetId; after loading it holds the object as `std::shared_ptr<T>`.
- `AssetResolver`: interface `resolve(AssetId, tag) -> Task<expected<std::shared_ptr<Resource>, ResourceError>>`. resource_loader implements it and passes it to the load functions.
- `to_json(const Resource&)` and `to_cbor(const Resource&)`: writers, pure functions, return bytes or text.
- `from_json(text, AssetResolver&)` and `from_cbor(bytes, AssetResolver&)`: readers, return Tasks because they resolve references.
- `load_resource(path, AssetResolver&)` and `save_resource(path, const Resource&)`: through vfs, return Tasks.
- `tag_of(const Resource&)` and `version_of(const Resource&)`: the registered tag and version of a live object.
- `ResourceError` (enum class): UnknownTag, NotRegistered, VersionMismatch, Malformed, UnresolvedRef, RefCycle, WrongCategory, Io.

## Consumer summary
For agents of modules that declare or load Resource classes: materials, shader_gen, scene_loader, resource_loader, editor.
- Derive from Resource and register once with a tag and a version (B1, B9, B10).
- Only fields that differ from the default are written. Changing a default changes every file that does not store that field (B3, B4).
- A raw pointer, a reference or a Handle field does not compile (Design rules).
- A nested resource is a `std::shared_ptr<T>`. Object identity is kept on load (B6).
- Another resource is a `ResourceRef<T>`. In a file it is its AssetId as a plain number. A load with an unresolved reference fails as a whole (B8).
- `load_resource` and `save_resource` return Tasks; their results arrive on the loop thread (B16).
- `.res` for resources, `.scn` for scenes. `load_resource` of a `.scn` path gives WrongCategory (B12).
- Saving is atomic (B15). Saving the same object twice gives the same bytes (B5).
- Renaming a C++ class changes nothing in files; changing a tag makes old files UnknownTag (B9).
- A version mismatch fails in the game (B10). Migrations live in the editor only (ADR-027).

## Threading model
Registration and the tag table: main thread, at startup (B17). `to_json` and `to_cbor` are pure and may be called from any thread after startup. `from_*`, `load_resource` and `save_resource` and their results: loop thread, as vfs (vfs B14). No thread is created by this module. Agrees with docs/constraints.md.

## Behavior rules
- B1: Only classes derived from Resource and registered with `register_resource` are saved or loaded. Saving an unregistered class is a caller violation: check logs it and the call returns NotRegistered.
- B2: The saved fields are the public reflected fields of the class and its bases, and the private fields the class registers (reflection B4). Base fields come first; each class's fields follow in declaration order.
- B3: A field equal to its default is not written. The default is the value of a default-constructed instance. Aggregates compare field by field (reflection B26). A null nested resource is the default; a non-null one is always written.
- B4: A change to a default in C++ changes every loaded object whose file does not store that field. This is intended (ADR-037).
- B5: Writing is deterministic: the same object gives the same bytes. Local ids follow the first-seen order of B2 (serialization B10).
- B6: A nested resource is written once per file. On load, every reference to it is the same object.
- B7: A cycle through nested resources gives RefCycle on save and on load.
- B8: `ResourceRef` is written as its AssetId number. Load resolves all of them through the resolver before the owner is returned. An unresolved one gives UnresolvedRef, and no object is returned.
- B9: The file's type is its tag. Renaming the C++ class changes nothing. Registering a tag twice, or two tags with one 32-bit id, is a check failure at registration (ADR-028).
- B10: A file whose version differs from the build's version for its type gives VersionMismatch. The game has no migration code (ADR-027).
- B11: An unknown field is skipped with a warning; a missing field takes its default (serialization B6, B7).
- B12: The extension gives the category: `.res` for resources, `.scn` for scenes. `load_resource` of a `.scn` path gives WrongCategory. The class is always read from the content (B9).
- B13: A runtime-only value in a field (a Handle or a TextureHandle) makes save fail with Malformed, and nothing is written.
- B14: A malformed file gives Malformed with the path of the failing field. No partial object is returned (serialization B8, B9).
- B15: Saving writes the whole file in one `write_file` call (ADR-026). If the write fails, the old file stays.
- B16: Load and save run as Tasks on the loop thread. The resolver is the one the caller passes; this module creates no thread.
- B17: Registration runs at startup on the main thread. Reads afterwards are safe from any thread.
- B18: `to_json` and `to_cbor` are pure. `from_json` and `from_cbor` are Tasks, because they resolve references.

## Design rules
- File root in JSON: `{"type": <tag>, "version": <int>, "data": {<changed fields>}}`. If the file has nested resources, the root also has `"nested": {"<local id>": {"type", "version", "data"}}`. The nested table is flat: all nested objects of one file are listed there.
- A reference to a nested resource in data is `{"ref": <local id>}`, an object, so it cannot be mistaken for an asset number.
- A reference to another asset in data is its AssetId as a plain number: a JSON number, or a CBOR unsigned integer. No wrapper, no hex text, no path. AssetId is stored as `uint64_t`, and its values are below 2^52 (common, ADR-036); both forms carry it exactly (serialization B5, B19).
- The 13-digit hex form of an AssetId is only the name of a cooked file (ADR-036). It never appears in a Resource file.
- Local ids are integers from 1, assigned in the order of first appearance during the walk of B2.
- CBOR has the same structure. Keys are the 32-bit stable ids of field names (serialization B3). Tags are 32-bit ids of the tag.
- Allowed field kinds, checked at compile time: scalars, strings, enums, nested aggregates, sequences and maps with allowed keys (serialization); Vector2, Vector3, Vector4, Color (math); TextureValue holding a res:// path; `std::shared_ptr<T>` and `ResourceRef<T>` with T derived from Resource. Any other kind is a compile error, including raw pointers, references and Handle types.
- Tags are ASCII, using lowercase letters, digits, `_` and `.`; for example `materials.surface_def`.
- Base classes are registered through entt::meta base registration (default).
- Writes go through vfs `write_file` only (ADR-026).
- Parameter lists of materials and shaders (Q-036, closed) are not this module's concern; they are data inside a Resource class of materials and shader_gen.

## User messages
None.

## Test strategy
doctest, `tests/resource_test.cpp` (ADR-010). Fakes: an in-memory vfs (vfs fake) and a fake `AssetResolver` that returns objects from a map. Test classes live in `tests/`: a base class and a derived class with two and one field; a holder of a nested resource; a holder of a ResourceRef.
- A default object gives empty data; a changed field is the only one written (B3). A changed default alters a load without the field (B4).
- Inheritance order (B2); a private field registered by its class is saved (B2).
- Round trip through JSON and through CBOR gives equal objects; the two formats agree (serialization B1, B2).
- Golden JSON text and golden CBOR bytes of one sample (B5).
- A shared nested object is stored once and is one object after load (B6). A cycle gives RefCycle (B7).
- A ResourceRef is written as a plain AssetId number in JSON and CBOR; an unresolved one fails the whole load (B8). An AssetId at 2^52 − 1 round-trips exactly (serialization B19).
- Unknown tag gives UnknownTag; a version mismatch gives VersionMismatch (B10); an unknown field is skipped with one warning; a missing field takes its default (B11).
- A `.scn` path given to `load_resource` gives WrongCategory (B12); the class is read from content, not from the extension (B12).
- A TextureHandle in a field: save gives Malformed and writes nothing (B13). A malformed field gives Malformed with its path (B14).
- A save whose write fails midway keeps the old file (B15).
- Registering one tag twice is a check failure (B9).
- Load results arrive on the loop thread, after FakeLoop turns (B16).
- Open gap, as in reflection: compile-fail checks for raw pointer and Handle fields need a compile-fail check, which does not exist yet.

## Decisions
- Global ADRs followed: ADR-037 (the rule of this module), ADR-027 (versions per type), ADR-032 (generic format for Resource types), ADR-036 (AssetId and cooked names), ADR-026 (atomic writes), ADR-025 (paths), ADR-028 (stable ids), ADR-024 (reflection through entt::meta), ADR-016 (annotations), ADR-003 (shared ownership of nested resources), ADR-009, ADR-010.
- Module decisions, 2026-12-27 (no ADR): the file root shape and the flat nested table; local ids from 1; ResourceRef holds an AssetId until resolved; AssetId in data is a plain number; the tag charset; save fails on runtime-only values.
- Open: none in this module. Q-036 (parameter lists) is closed and is about materials and shader_gen.
