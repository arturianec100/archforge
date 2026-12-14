# Module: reflection

Max 120 lines (docs/README.md). Contract only.

## Requirements (from the human)
- Reflection is mandatory; it is not dropped for binary size or build time. (confirmed)
- Aggregates: public non-static fields are described by `reflect`. (confirmed)
- Runtime reflection is entt::meta, used by its own names, with no wrapper (ADR-024). Classes with private state register themselves in their .cpp through the entt::meta factory. (confirmed)
- Attributes sit beside the field as annotated<T, Attrs...> (ADR-016). (confirmed)
- The set of attribute types is open: any struct can be an attribute. A reader that does not know an attribute keeps it and ignores it. (confirmed)
- Attribute kinds for now: flags hidden_in_inspector, read_only, no_save; values range, step, unit, tooltip, category, name, asset_type. New kinds come with the editor, after the first full engine version. (confirmed)
- Accessors are plain overloads (ADR-018). (confirmed)
- Stable ids are hashed_string::hash_type, 64 bits (ADR-019). (confirmed)
- One path syntax for code, config and resources. (confirmed)
- Migration of saved data belongs to serialization and savegame. Network delta sync is not part of this contract. (confirmed)
- The core of this module (annotated, attribute registration, attribute lookup) is written in one interactive web-chat session with a strong model. Other modules are not. (confirmed; process note, see docs/constraints.md, Agent limits)

## Purpose
Describes the data and methods of a type. At compile time: public fields of aggregates and their annotated attributes. At run time: names, paths and attributes of types that registered themselves, through entt::meta. Serves serialization, the editor, config, bindings, tween and scene_loader.
NOT: codecs (serialization), widgets (editor_panels), migrations (serialization, savegame).

## Public API
- `annotated<T, Attrs...>`: a field value with its attributes; behaves as T. `strip_annotations_t<T>`: the plain type of a field.
- Attribute structs: one per kind, each with a stable ASCII name. The helpers used in a field declaration (range, unit, category, asset_type<T>, and the flags) are constexpr values of these structs.
- `attribute<A>(field)`: the attribute of type A if the field has it, else empty. `attribute_ids(field)`: the stable ids of all attributes of a field, known or not.
- Field queries over aggregates (wrapping reflect): count, name and type by index, visit in declaration order.
- Run time, through entt::meta used directly: registration by factory, lookup by name or id, get and set of data, call of functions, listing of data and properties. Callers include entt headers themselves.
- Path parser: "transform.position.x", "materials[0].tint". Parsed once; names are resolved through entt::meta.
- Containers: entt::meta's sequence and associative traits where they fit (verify); other containers (flat_map) need a trait registered by this module.
- Enum helpers: name_of(value), value_of(name), bit flag sets.
- Stable ids: hashed_string::hash_type of an ASCII name.

Operations and their consumers (no operation without a consumer):

| Operation | Needed by |
|---|---|
| enumerate fields with their attributes | editor, config, serialization |
| get and set by path | tween, bindings, config, resources |
| enum name and value, bit flags | editor, files, logs |
| sequence and map access | editor, serialization |
| optional, Handle, AssetId: has, value, valid, id | editor, serialization, scene_loader |
| attribute by type, attribute ids | inspector, config, editor |
| stable type and field id | serialization, savegame |
| default-construct an element to add it to a list | editor (verify: element needs a default constructor) |

## Consumer summary
- A field declared `annotated` behaves as its plain type (B3, B9, B10). Generic code takes the plain type with `strip_annotations_t`.
- Field queries over aggregates give public non-static fields in declaration order (B1, B2).
- Runtime reflection is entt::meta. Types are found by name or id only after they registered at startup (B8). A failed get, set or call returns empty and is reported (B7).
- Attributes are read by type with `attribute<A>(field)`. An unknown attribute id is ignored, not an error (B18, B19).
- A serialization key is the field's name attribute if present, else its member name. Its stable id is a 64-bit hash of an ASCII name (B14, B15).
- Registration runs on the main thread at startup. Afterwards reads are safe from any thread.

## Threading model
Registration (factories in class .cpp files, attribute registration) runs on the main thread at startup. After startup nothing is written, so reads are safe from any thread. No locks. Agrees with docs/constraints.md.

## Behavior rules
- B1: Field queries count only public non-static data members of an aggregate. Static members are not fields.
- B2: Fields are visited in declaration order.
- B3: A field declared `annotated<T, ...>` is reported as `annotated`. Generic code gets T with `strip_annotations_t`.
- B4: Private data members are not reflected by `reflect`. They are visible through the runtime layer only if their class registers them.
- B5: removed (describe<T>, ADR-024).
- B6: removed (describe<T>, ADR-024).
- B7: A runtime get, set or call with an unknown path, wrong argument count or wrong type returns empty and is reported with `check` (ADR-009). It does not abort.
- B8: Runtime lookup by name or id finds only types registered at startup.
- B9: `sizeof(annotated<T, Attrs...>) == sizeof(T)` for any attribute list.
- B10: `annotated<T, ...>` converts implicitly to `T&` and `const T&` and assigns from `T`.
- B11: removed (describe<T> order).
- B12: A setter's result is returned unchanged. Reflection adds no edit hook and no dirty flag.
- B13: Enum name lookup returns empty for a value with no name. Value lookup returns empty for an unknown name.
- B14: A stable id is the hash_type of an ASCII name. A non-ASCII name is rejected with `check`. In dev builds, two names with the same id are reported with `check` at registration.
- B15: A field's serialization key is its name attribute if present, else its member name. Its CBOR key is the stable id of that key.
- B16: Registering a container type that has no sequence or associative trait is reported with `check` at registration (verify what entt does here).
- B17: An attribute is a struct with a stable ASCII name. Its id is the hash of that name (B14).
- B18: `attribute<A>(field)` returns A when the field has an attribute with A's id, else empty.
- B19: A reader that meets an attribute id it does not know keeps the id and ignores the attribute. It is not an error and reports nothing.
- B20: Two attribute types with the same id are reported with `check` at registration in dev builds (as B14).

## Design rules
- `annotated` has one data member: the value, public.
- Attribute structs are plain copyable structs. A field's attributes are stored as entt::meta properties keyed by the attribute's stable id (default).
- An attribute's stable id is the hash of its ASCII name, which the struct declares (default).
- Names of attributes and of registered members are ASCII.
- Registration code lives in the .cpp of the class, never inside the class and never in another module's header.
- Path syntax: dotted names and `[index]`. One parser for code, config and resources.
- Accessors: getter `x()`, setter `x(value)`, field `x_` (ADR-018). `annotated` carries attributes only.
- Stable id type is `hashed_string::hash_type`; ENTT_ID_TYPE comes from the common target (ADR-019).
- Adding a container kind needs one trait; callers do not change.
- reflect limits: 64 fields per aggregate without P1061; enum names are searched in 0..128 by default.

## Test strategy
- doctest, one file `tests/reflection_test.cpp` (ADR-010). Compile-time checks with static_assert: B1, B2, B3, B9, B10.
- Runtime checks: B7, B8, B12, B13, B14, B15, B18, B19, B20. The open-set test (B19) uses a test-only attribute struct that the test reader does not know.
- Hash tests: known-answer FNV-1a 64 vectors for hashed_string; a golden table `tests/golden/stable_ids.txt` generated by an independent Python FNV-1a 64 script; a static_assert that hash_type is 64 bits; a collision check on 10^6 random ASCII strings (none expected).
- Test types (an aggregate with annotated fields; a class with private state and its registration) live in `tests/`.
- No fakes: the module is in-memory data.
- Expected compile errors (a wrong member pointer type in an entt registration) are checked by hand in spikes/reflection_stack/ until a compile-fail check exists. Open gap.
- Tests link the whole API into one executable, so size-report sees all code (docs/lifecycle.md).

## Decisions
- Global: ADR-009, ADR-010, ADR-016, ADR-018, ADR-019, ADR-024 (replaces ADR-017).
- No open questions for this module.
- Before implementation: docs/libs/entt.md (docs/libs rule 10: common and reflection use entt directly). Pinned version and the property and factory calls to be verified there.
