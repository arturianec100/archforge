# Module: resource

Contract only. Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Any class derived from Resource and registered in reflection can be saved to and loaded from a file. The engine does the serialization; user code writes none. (confirmed 2026-12-27, ADR-037)
- All reflected fields are saved, inherited ones included. Annotations (ADR-016) give editor hints and limits. (confirmed)
- A file stores only the fields that differ from the class default. (confirmed)
- A nested resource is stored in its file under a local id; the same object referenced twice is stored once. (confirmed)
- A reference to another resource in a file is its ResourceId, written as a plain number, with no path. (confirmed 2026-12-27)
- Every Resource file holds its ResourceId in its root, as `id`. The id is not a data field. (confirmed 2026-12-27)
- In code, a reference to another resource is ResourceRef<T>. It holds the id before load and a slot after load (ADR-039). (confirmed 2026-12-27)
- A texture value in a material is a ResourceRef to a cooked Texture. No field holds a path to a resource. Paths in data may be allowed later. (decided 2026-12-27)
- Raw pointers and handles are not fields of a Resource class. (confirmed)
- Each type has a stable tag given at registration. Renaming the C++ class does not change files. (confirmed)
- Source files are JSON in dev. The extension gives the category: `.res` for resources, `.scn` for scenes. The type is read from the file content, never from the extension. (confirmed)
- Versions are per type (ADR-027). The game refuses another version; the editor migrates. (confirmed)
- Resource classes: MaterialDef, MaterialInstance, MaterialSchema, GeneratedTextureRecipe, GeneratedTexture, scenes and prefabs. Not Resource: ECS components, cooked binary formats, Handle and GPU objects, runtime state, PNG results of GeneratedTexture. (confirmed)
- A component value is a field kind of its own: a registered component type with its changed fields, stored with its tag and version. An entity reference inside it is a NodePath in the file. (decided 2026-12-30, Q-038 A)
- In a `.scn` file, a reference to a scene or resource that does not resolve (missing file or wrong type) is skipped with a warning and kept on save. A `.res` file keeps the failure of B8. (decided 2026-12-30, Q-040 A; `.res` default)

## Purpose
One generic file format for every saved class, one rule for what a file stores, and one reference type for other resources. Owns the Resource base class, tag registration, ResourceRef, and the component value kind.
It is NOT the field list and value kinds (reflection), NOT the JSON and CBOR codecs (serialization), NOT loading, caching and slots (resource_loader), NOT file access (vfs), NOT scene entities and their overrides (ecs, scene, scene_loader), NOT cooked binary formats (resource_formats, renderer).

## Public API
- `Resource`: base class. Holds `id` (ResourceId), written only as the file root `id`, never as a data field. No other reflected fields. Virtual destructor.
- `register_resource<T>(tag, version, category)`: called once at startup from the .cpp of T. Records the tag, the version and the category (`res` or `scn`). Registers T and its base in entt::meta. Checks at compile time that each reflected field has an allowed kind (Design rules).
- `register_component<C>(tag, version)`: called once at startup for a component type that scene files may hold. Records the tag and the version. A component type is not a Resource: it has no id and no file of its own.
- `ResourceRef<T>`: holds a ResourceId. After `ResourceSlots::resolve` it also holds a slot (index and generation) and a pointer to its ResourceSlots. Copying adds one holder; destroying removes one (ADR-039). `get()` returns `std::shared_ptr<const T>`, empty when unresolved or stale. `id()` returns the ResourceId.
- `ResourceSlots` (interface, implemented by resource_loader): `resolve(ResourceId, type_key)` returns `Task<expected<SlotRef, ResourceError>>`; `add_holder(SlotRef)`; `release_holder(SlotRef)`; `content(SlotRef)` returns `std::shared_ptr<const void>`. SlotRef is an index and a generation.
- Nested resource field: `std::shared_ptr<T>`, where T derives from Resource. The parent object owns it.
- Component value field: an `EntityRef` inside a component is one value that holds the entt::entity (null until instantiate) and the NodePath text. The file holds the path only (scene_loader, Design rules).
- `to_json(const Resource&)` and `to_cbor(const Resource&)`: pure writers, return text or bytes.
- `from_json(text, ResourceSlots&)` and `from_cbor(bytes, ResourceSlots&)`: return `Task<expected<std::shared_ptr<Resource>, ResourceError>>`, because they resolve references.
- `save_resource(path, const Resource&)`: writes through vfs and returns a Task. Used by the editor.
- `tag_of`, `version_of`, `category_of`: the registered values of a live object.
- `ResourceError` (enum class): UnknownTag, NotRegistered, VersionMismatch, Malformed, MissingId, UnresolvedRef, RefCycle, WrongCategory, WrongType, NotFound, Io.

## Consumer summary
For agents of modules that declare or load Resource classes or component types: materials, shader_gen, scene_loader, resource_loader, editor.
- Derive from Resource and register once with a tag, a version and a category (B1, B9, B10, B12).
- Only fields that differ from the default are written. Changing a default changes every file that does not store that field (B3, B4).
- Raw pointers, references and Handle fields do not compile (Design rules).
- A nested resource is a `std::shared_ptr<T>`. Object identity is kept on load (B6).
- Another resource is a `ResourceRef<T>`. In a file it is its ResourceId as a plain number. In a `.res` file a load with an unresolved reference fails as a whole (B8); in a `.scn` file it is skipped with a warning and kept (B21).
- A component type is registered with `register_component` and held in a scene by its tag (B19, B20).
- `from_json` and `from_cbor` are Tasks: they need a ResourceSlots, which resource_loader provides (B16).
- Each file's root `id` is the object's `id`. The editor assigns a new id when it creates a resource (B20).
- A file's type is its tag, read from content. A file of the wrong category for its extension gives WrongCategory (B12).
- Saving is atomic (B15). Saving the same object twice gives the same bytes (B5).
- Renaming a C++ class changes nothing in files. Changing a tag makes old files UnknownTag (B9).
- A version mismatch fails in the game (B10). Migrations live in the editor only (ADR-027).

## Threading model
Registration and the tag table: main thread, at startup (B17). `to_json` and `to_cbor` are pure and may run on any thread after startup. `from_json`, `from_cbor`, `save_resource`, their results and all ResourceRef copies and destructions: loop thread, as vfs (vfs B14). No thread is created by this module. Agrees with docs/constraints.md.

## Behavior rules
- B1: Only classes derived from Resource and registered with `register_resource` are saved or loaded. Saving an unregistered class is a caller violation: check logs it and the call returns NotRegistered.
- B2: The saved fields are the public reflected fields of the class and its bases, and the private fields the class registers (reflection B22). Base fields come first; each class's fields follow in declaration order.
- B3: A field equal to its default is not written. The default is the value of a default-constructed instance. Aggregates compare field by field (reflection B26). A null nested resource is the default; a non-null one is always written.
- B4: A change to a default in C++ changes every loaded object whose file does not store that field. This is intended (ADR-037).
- B5: Writing is deterministic: the same object gives the same bytes. Local ids follow the first-seen order of B2 (serialization B10).
- B6: A nested resource is written once per file. On load, every reference to it is the same object.
- B7: A cycle through nested resources gives RefCycle on save and on load.
- B8: A ResourceRef in a `.res` file is written as its ResourceId number. Load resolves every ResourceRef through ResourceSlots::resolve before the owner is returned. A resolve that fails fails the owner with the same error, and no object is returned.
- B9: The file's type is its tag. Renaming the C++ class changes nothing. Registering a tag twice, or two tags with one 32-bit id, is a check failure at registration (ADR-028).
- B10: A file whose version differs from the build's version for its type gives VersionMismatch. The game has no migration code (ADR-027).
- B11: An unknown field is skipped with a warning. A missing field takes its default (serialization B6, B7).
- B12: A class has one category, `res` or `scn`, given at registration. The file extension must match the category of the content's tag. A mismatch gives WrongCategory on save and on load. The class is always read from the content (B9).
- B13: A runtime-only value in a field (a Handle or a GPU object) makes save fail with Malformed, and nothing is written.
- B14: A malformed file gives Malformed with the path of the failing field. No partial object is returned (serialization B8, B9).
- B15: Saving writes the whole file in one `write_file` call (ADR-026). If the write fails, the old file stays.
- B16: `from_json`, `from_cbor` and `save_resource` run as Tasks on the loop thread. The ResourceSlots is the one the caller passes. This module creates no thread.
- B17: Registration runs at startup on the main thread. Reads afterwards are safe from any thread.
- B18: `to_json` and `to_cbor` are pure. `from_json` and `from_cbor` are Tasks, because they resolve references.
- B19: A component value is written with its tag and version, then its changed fields (B3 applies per field). A component tag that is not registered gives UnknownTag on load; the component is skipped with a warning and kept on save (scene_loader B10).
- B20: A component value's version differs from the build's version for its tag: the component is skipped with a warning and kept on save (the scene file is not refused). A component has no migration code in the game (ADR-027).
- B21: In a `.scn` file, a ResourceRef that does not resolve (missing file or wrong type) is skipped with a warning and kept on save; the owner is returned, with the reference empty in memory. In a `.res` file it is B8.
- B22: `from_*` results are the same whatever the order of resolution; references are resolved in file order, the first failure is the one reported.
- B23: A file with an `id` in its root that is not a valid ResourceId (above 2^52 − 1) gives Malformed.
- B24: `EntityRef` values are written as their NodePath text. A NodePath is never written as an entity id.

## Design rules
- File root in JSON: `{"id": <ResourceId>, "type": <tag>, "version": <int>, "data": {<changed fields>}}`. If the file has nested resources, the root also has `"nested": {"<local id>": {"type", "version", "data"}}`. The nested table is flat: all nested objects of one file are listed there.
- A reference to a nested resource in data is `{"ref": <local id>}`, an object, so it cannot be taken for an id.
- A reference to another resource in data is its ResourceId as a plain number: a JSON number or a CBOR unsigned integer. No wrapper, no text, no path. ResourceId is stored as `uint64_t`; its values are below 2^52 (common, ADR-036). Both forms carry it exactly (serialization B5, B19).
- A component value in a scene node is an object `{"type": <component tag>, "version": <int>, "data": {<changed fields>}}`. It is written in the scene's node record, not as a nested resource and not with a local id.
- An entity reference inside a value is its NodePath text (ADR-029).
- CBOR has the same structure. Field keys are the 32-bit stable ids of field names (serialization B3). The four root keys are fixed small integers defined in the module's header.
- Local ids are integers from 1, assigned in the order of first appearance during the walk of B2. They exist only for nested resources.
- Allowed field kinds, checked at compile time: scalars, strings, enums, nested aggregates, sequences and maps with allowed keys (serialization); Vector2, Vector3, Vector4 and Color (math); `std::shared_ptr<T>` with T derived from Resource (nested); `ResourceRef<T>` with T a registered Resource class or a registered cooked type; a registered component type (component value); `EntityRef`. Any other kind is a compile error, including raw pointers, references and Handle types.
- Tags are ASCII: lowercase letters, digits, `_` and `.`. Example: `materials.surface_def`.
- Categories are `res` and `scn` only. A component tag is not a category: components are not files.
- Base classes are registered through entt::meta base registration (default).
- Every write goes through vfs `write_file` (ADR-026).
- Values that are not data (GPU objects, handles, runtime state) are never reflected fields of a Resource class.

## User messages
None.

## Test strategy
doctest, `tests/resource_test.cpp` (ADR-010). Fakes: an in-memory vfs; a fake ResourceSlots that resolves ids from a map and counts holders; a fake clock and FakeLoop for Task completion. Test classes live in `tests/`: a base class and a derived class with two and one field; a holder of a nested resource; a holder of a ResourceRef; a registered component type with one field and an entity reference.
- A default object gives empty data; a changed field is the only one written (B3). A changed default alters a load without the field (B4).
- Inheritance order (B2); a private field registered by its class is saved (B2).
- Round trip through JSON and through CBOR gives equal objects; the two formats agree (serialization B1, B2).
- Golden JSON text and golden CBOR bytes of one sample (B5).
- A shared nested object is stored once and is one object after load (B6). A cycle gives RefCycle (B7).
- A ResourceRef is written as a plain ResourceId number in JSON and CBOR. An unresolved one fails the whole load in a `.res` (B8) and is skipped in a `.scn` (B21). A ResourceId at 2^52 − 1 round-trips exactly (serialization B19); a root id above it gives Malformed (B23).
- Holder count: copying and destroying a ResourceRef changes it by one (ADR-039).
- Unknown tag gives UnknownTag; a version mismatch gives VersionMismatch (B10); an unknown field is skipped with one warning; a missing field takes its default (B11).
- A `.scn` file whose content is a `res` class gives WrongCategory (B12); the class is read from content, not from the extension (B9).
- A runtime-only value in a field: save gives Malformed and writes nothing (B13). A malformed field gives Malformed with its path (B14).
- A save whose write fails midway keeps the old file (B15).
- A root without `id` gives MissingId (B19 of the old numbering is B25 in resource_loader; here B19 is the component rule). An `id` inside data is skipped (B11).
- Component value: an unregistered tag is skipped and kept (B19); a component of an old version is skipped and kept (B20); an EntityRef is written as its path text and never as a number (B24).
- Registering one tag twice is a check failure (B9).
- Load results arrive on the loop thread, after FakeLoop turns (B16).
- Open gap, as in reflection: compile-fail checks for raw pointer and Handle fields need a compile-fail check, which does not exist yet.

## Decisions
- Global ADRs followed: ADR-037 (the rule of this module), ADR-039 (ResourceRef holds a slot and counts holders), ADR-003 (ownership of resources: set by ADR-039; nested resources are owned by their parent), ADR-027 (versions per type), ADR-032 (generic format for Resource types), ADR-036 (ResourceId and file ids), ADR-026 (atomic writes), ADR-025 (paths), ADR-028 (stable ids), ADR-024 (reflection through entt::meta), ADR-016 (annotations), ADR-029 (NodePath for entity references), ADR-009, ADR-010.
- Module decisions, 2026-12-27 (no ADR): the file root shape and the flat nested table; local ids from 1; ResourceRef holds a ResourceId until resolved; ResourceId in data is a plain number; the id is the file root and not a data field; the tag charset; categories `res` and `scn`; save fails on runtime-only values; a material's texture value is a ResourceRef to a cooked Texture.
- Module decisions, 2026-12-30 (no ADR; Q-038 A, Q-040 A): component value as a field kind with its own tag and version; `.scn` skips unresolved references and keeps them; an entity reference is written as NodePath.
- Open: none in this module.
