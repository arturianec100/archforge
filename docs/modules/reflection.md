# Module: reflection

Max 120 lines (docs/README.md). Contract only.

## Requirements (from the human)
- Reflection is mandatory; it is not dropped for binary size or build time. (confirmed)
- Aggregates: only public non-static fields are reflected. (confirmed)
- Classes with private invariants are described outside the class by describe<T> (ADR-017). (confirmed)
- Attributes sit beside the field as annotated<T, Attrs...> (ADR-016). (confirmed)
- Attribute kinds, modeled on UPROPERTY: flags (hidden_in_inspector, read_only, no_save), values (range, step, unit, tooltip), asset_type, category, name. (confirmed; names are defaults)
- Runtime access is a narrow layer over entt::meta; entt types do not leave the module (ADR-017). (confirmed)
- Runtime registration serves config, data files and bindings now; inspector attributes wait for the editor. (confirmed)
- Accessors are plain overloads (ADR-018). (confirmed)
- Stable ids are hashed_string::hash_type, 64 bits (ADR-019). (confirmed)
- One path syntax for code, config and resources. (confirmed)
- Migration of saved data belongs to serialization and savegame. Network delta sync is not part of this contract. (confirmed)

## Purpose
Describes the public data and public methods of a type, at compile time, and for registered types at run time. Serves serialization, the editor, config, bindings, tween and scene_loader.
NOT: codecs (serialization), widgets (editor_panels), migrations (serialization, savegame).

## Public API
- `annotated<T, Attrs...>`: a field value with its attributes. Behaves like T. `strip_annotations_t<T>`: plain type of a field.
- Attribute values: constexpr functions and variable templates (category, range, step, unit, tooltip, name, asset_type<T>); flags hidden_in_inspector, read_only, no_save.
- Field queries over aggregates (wrapping reflect): count, name and type by index, get by name, visit in declaration order.
- `describe<T>`: a specialization with a constexpr list of members, in declaration order: `method<Ptr>{name}`, `property<Getter>{name}` (read only), `property<Getter, Setter>{name}`.
- Enum: name_of(value), value_of(name), bit flag sets.
- Path: "transform.position.x", "materials[0].tint". Parsed once into a path with cached indices; get and set through it.
- Runtime layer: find a type by id or name (registered types only); get, set and call through a path; enumerate fields; sequence and map access; read an attribute by its attribute type.
- Containers: `sequence_traits<C>` and `map_traits<C>`, one specialization per container type. Built in: std::vector, flat_map. Value types: optional, Handle<T>, AssetId, std::string.
- Stable ids: type id and field key, each a hashed_string::hash_type of an ASCII name.

Operations and their consumers (no operation without a consumer):

| Operation | Needed by |
|---|---|
| enumerate fields: name, type, attributes | editor, config, serialization |
| get and set by path (parse once, index cache) | tween, bindings, config, resources |
| enum name and value, bit flags | editor, files, logs |
| sequence: size, at, insert, erase, clear, iterate | editor, serialization |
| map: size, iterate, find, insert, erase | editor, serialization |
| optional: has, value, reset | editor, serialization |
| Handle, AssetId: valid, id, asset type from attribute | editor, scene_loader |
| read attribute by attribute type | inspector, config |
| stable type and field id (hash_type) | serialization, savegame |
| default-construct an element (add item to a list) | editor (to check: element needs a default constructor) |

## Consumer summary
- A field may be `annotated`. Generic code takes its plain type with `strip_annotations_t` (B3).
- Field queries give public non-static fields in declaration order (B1, B2).
- A class with private state is used through `describe<T>`. A missing specialization is a compile error (B5).
- Runtime access by name or path works only for types registered at startup (B8). A failed call returns empty and is reported (B7).
- A setter's result comes back unchanged. Reflection adds no hooks (B12).
- A serialization key is the name attribute if present, else the member name. Its stable id is a 64-bit hash of an ASCII name (B14, B15).
- After startup any thread may read. Registration runs on the main thread only.

## Threading model
Registration (runtime layer, describe specializations) runs on the main thread at startup. After startup nothing is written, so reads are safe from any thread. No locks. Agrees with constraints.md.

## Behavior rules
- B1: Field queries count only public non-static data members of an aggregate. Static members are not fields.
- B2: Fields are visited in declaration order.
- B3: A field's reported type is `annotated<T, ...>` when declared so. Generic code gets T with `strip_annotations_t`.
- B4: Private data members are not reflected and are not reachable through the runtime layer.
- B5: A type used through `describe<T>` without a specialization is a compile error at first use.
- B6: A describe entry whose pointer type differs from the member's declared type is a compile error.
- B7: A runtime get, set or call with an unknown path, wrong argument count or wrong type returns an empty result and is reported with `check` (ADR-009). It does not abort.
- B8: Runtime lookup by name or id finds only types registered at startup.
- B9: `sizeof(annotated<T, Attrs...>) == sizeof(T)` for any attribute list.
- B10: `annotated<T, ...>` converts implicitly to `T&` and `const T&` and assigns from `T`.
- B11: `describe<T>` entries are visited in the order of the specialization.
- B12: A setter's result is returned unchanged. Reflection adds no edit hook and no dirty flag.
- B13: Enum name lookup returns empty for a value with no name. Value lookup returns empty for an unknown name.
- B14: A stable id is the hash_type of an ASCII name. A non-ASCII name is rejected with `check`. In dev builds, two names with the same id are reported with `check` at registration.
- B15: A field's serialization key is its `name(...)` attribute if present, else its reflect member name. Its CBOR key is the stable id of that key.
- B16: A container type without a sequence or map trait is a compile error at first use of the runtime layer.

## Design rules
- `annotated` has one data member: the value, public.
- Attribute values are structural constexpr values. Strings in attributes are `fixed_string<N>`; attribute types are templated on N where they hold a string.
- Names of describe members and attributes are ASCII.
- Path syntax: dotted names and `[index]`. One parser for code, config and resources.
- entt and reflect types appear only in the module's own sources and private headers.
- Adding a container alternative needs one trait specialization. Layer and editor code do not change.
- describe<T> is specialized in a .cpp or a separate header, never inside the class.
- Accessors: getter `x()`, setter `x(value)` (ADR-018). Annotated carries attributes only.
- Stable id type is `hashed_string::hash_type`; ENTT_ID_TYPE comes from the common target (ADR-019).
- reflect limits: 64 fields per aggregate without P1061; enum names are searched in 0..128 by default.

## Test strategy
- doctest, one file `tests/reflection_test.cpp` (ADR-010). Compile-time checks with static_assert: B1, B2, B3, B9, B10, B11, B16.
- Runtime checks: B7, B8, B12, B13, B14, B15.
- Hash tests: known-answer FNV-1a 64 vectors for hashed_string, a golden table `tests/golden/stable_ids.txt` generated by an independent Python FNV-1a 64 script, a static_assert that hash_type is 64 bits, and a collision check on 10^6 random ASCII strings (none expected).
- Test types (an aggregate with annotated fields; a class with a private counter and its describe<T>) live in `tests/`.
- No fakes: the module is compile-time and in-memory data.
- B5 and B6 are compile errors, not tests. Until a compile-fail check exists they are checked by hand in spikes/reflection_stack/. Open gap.
- Tests link the whole API into one executable, so size-report sees all code (docs/lifecycle.md).
- Spike results are not tests.

## Decisions
- Global: ADR-009, ADR-010, ADR-016, ADR-017, ADR-018, ADR-019.
- No open questions for this module.
- Before implementation: docs/libs/reflect.md and docs/libs/entt.md (rule 10), written by the human.
