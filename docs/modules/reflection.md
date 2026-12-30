# Module: reflection

Contract only.

## Requirements (from the human)
- Reflection is mandatory; it is not dropped for binary size or build time. (confirmed)
- Aggregates: public non-static fields are described by `reflect`. (confirmed)
- Runtime reflection is entt::meta (ADR-024). Callers may use entt directly; checked helpers in this module wrap the common paths. Classes with private state register themselves in their .cpp through the entt::meta factory. (confirmed)
- Attributes sit beside the field as annotated<T, Attrs...> (ADR-016). (confirmed)
- The set of attribute types is open: any struct can be an attribute. A reader that does not know an attribute keeps it and ignores it. (confirmed)
- Attribute kinds for now: flags hidden_in_inspector, read_only, no_save; values range, step, unit, tooltip, category, name, asset_type. New kinds come with the editor, after the first full engine version. (confirmed)
- Accessors are plain overloads (ADR-018). (confirmed)
- Stable ids are hashed_string::hash_type, 32 bits (ADR-028). (confirmed)
- One path syntax for code, config and resources. (confirmed)
- Migration of saved data (game) belongs to savegame. Migration of asset data belongs to the editor (ADR-027). Network delta sync is not part of this contract. (confirmed)
- The field kinds that Resource classes may use, and the closed set of value kinds for data-driven parameters, are declared here (ADR-037; Q-036 closed 2026-12-27). (confirmed)
- The core of this module (annotated, attribute registration, attribute lookup) is written in one interactive web-chat session with a strong model. Other modules are not. (confirmed; process note, see docs/constraints.md, Agent limits)
- A component type is a class that declares the static member `IS_COMPONENT` set to true. A field of component type is a component value, saved by resource (Q-038 A). (decided 2026-12-30)
- A reference to an entity in a field is `EntityRef`: its path text is the file form (ADR-029), its entity is runtime state. (decided 2026-12-30, Q-038 A)

## Purpose
Describes the data and methods of a type. At compile time: public fields of aggregates, their annotated attributes, and the kind of each field. At run time: names, paths and attributes of types that registered themselves, through entt::meta. Serves resource, serialization, the editor, config, bindings, tween and scene_loader.
NOT: codecs (serialization), file format and tags of Resource classes (resource), widgets (editor_panels), migrations (savegame, editor).

## Public API
- `annotated<T, Attrs...>`: a field value with its attributes; behaves as T. `strip_annotations_t<T>`: the plain type of a field.
- Attribute structs: one per kind, each with a stable ASCII name (B17). The helpers used in a field declaration (range, unit, category, asset_type<T>, and the flags) are constexpr values of these structs.
- `attribute<A>(field)`: the attribute of type A if the field has it, else empty. `attribute_ids(field)`: the stable ids of all attributes of a field, known or not.
- Field queries over aggregates (wrapping reflect): count, name and type by index, visit in declaration order.
- `reflected_fields<T>()`: the fields of a class and its bases, in the order of B22. Public fields and fields the class registers privately.
- `FieldKind` (enum class): Scalar, String, Enum, Aggregate, Sequence, Map, Vector, Color, TexturePath, ResourcePtr, ResourceRef, Component, EntityRef, Unsupported. `kind_of<T>`: the kind of a field type (B23).
- `ValueKind` (enum class): Float, Int32, Bool, Vector2, Vector3, Vector4, Color, TexturePath. The closed set of value kinds for data-driven parameters (B25). `value_kind_of<T>`: the kind of a C++ type, or a compile error.
- `EntityRef`: a struct with two public members: `entity` (entt::entity, null until a scene is instantiated; runtime state, never saved) and `path` (NodePath text, the file form, ADR-029). It is declared here because it is a field kind; scene_loader resolves it.
- `is_component<T>`: true when T declares the static member `IS_COMPONENT` set to true (B29).
- `field_equal(a, b)`: equality of two aggregates field by field, through reflected fields, nested aggregates included (B26).
- Run time, through entt::meta: registration by factory, lookup by name or id, get and set of data, call of functions, listing of data and properties.
- Checked helpers (ADR-024): `checked_get`, `checked_set`, `checked_call` on one member; `get_by_path`, `set_by_path`, `call_by_path` on a path. They follow B7 and B21.
- Path parser: "transform.position.x", "materials[0].tint". Parsed once; names are resolved through entt::meta.
- Containers: entt::meta's sequence and associative traits where they fit (verify). flat_map needs no trait of this module (verify which entt trait it matches).
- Enum helpers: name_of(value), value_of(name), bit flag sets.
- Stable ids: hashed_string::hash_type of an ASCII name, 32 bits (ADR-028).

Operations and their consumers (no operation without a consumer):

| Operation | Needed by |
|---|---|
| enumerate fields with their attributes | editor, config, serialization |
| reflected_fields, kind_of, field_equal | resource (save, defaults, kind check) |
| is_component, EntityRef | resource (component values, entity references), scene_loader |
| value_kind_of, ValueKind | materials (parameter values), shader_gen (schema entries) |
| get and set by path | tween, bindings, config, resources |
| enum name and value, bit flags | editor, files, logs |
| sequence and map access | editor, serialization |
| optional: has, value, emplace, reset | editor, serialization |
| Handle, AssetId: valid, id, set_id | editor, serialization, scene_loader |
| attribute by type, attribute ids | inspector, config, editor |
| stable type and field id | serialization, savegame |
| default-construct an element to add it to a list | editor (verify: element needs a default constructor) |

## Consumer summary
- A field declared `annotated` behaves as its plain type (B3, B9, B10). Generic code takes the plain type with `strip_annotations_t`.
- Field queries over aggregates give public non-static fields in declaration order (B1, B2).
- `reflected_fields<T>()` lists base-class fields first (B22). Use it, not `reflect` alone, for Resource classes.
- `kind_of<T>` says what a field is for saving. A component type has kind Component and an EntityRef field has kind EntityRef (B23, B29). Raw pointers, references and Handle types are Unsupported (B23, B24).
- `value_kind_of<T>` accepts only the eight value kinds; any other type is a compile error (B25).
- `field_equal` compares two values of one type field by field (B26). An EntityRef compares by its path only (B28).
- Runtime reflection is entt::meta. Types are found by name or id only after they registered at startup (B8). Callers may use entt directly or the checked helpers; the helpers report a failure as B7 and return empty (B21).
- Attributes are read by type with `attribute<A>(field)`. An unknown attribute id is ignored, not an error (B18, B19).
- A serialization key is the field's name attribute if present, else its member name. Its stable id is a 32-bit hash of an ASCII name (B14, B15).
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
- B14: A stable id is the 32-bit hash_type of an ASCII name (ADR-028). A non-ASCII name is rejected with `check`. In dev builds, two names with the same id are reported with `check` at registration.
- B15: A field's serialization key is its name attribute if present, else its member name. Its CBOR key is the 32-bit stable id of that key.
- B16: Registering a container type that has no sequence or associative trait is reported with `check` at registration (verify what entt does here).
- B17: An attribute type has a stable ASCII name: its NAME if the struct declares one, else its type name in snake_case. Its id is the hash of that name (B14).
- B18: `attribute<A>(field)` returns A when the field has an attribute with A's id, else empty.
- B19: A reader that meets an attribute id it does not know keeps the id and ignores the attribute. It is not an error and reports nothing.
- B20: Two attribute types with the same id are reported with `check` at registration in dev builds (as B14).
- B21: `checked_get`, `checked_set`, `checked_call`, `get_by_path`, `set_by_path` and `call_by_path` behave as B7 and add no other behavior.
- B22: `reflected_fields<T>()` lists the fields of the base classes first, in base declaration order, then the fields of T. Within one class, public fields come first in declaration order, then privately registered fields in registration order.
- B23: `kind_of<T>` returns: Scalar for bool, the integer types and float; String for std::string; Enum for enum types; Vector for Vector2, Vector3 and Vector4; Color for Color; TexturePath for TextureValue; EntityRef for EntityRef; Component for a class with `IS_COMPONENT` true (B29); Aggregate for a class with reflected fields; Sequence for a sequence container; Map for a map with allowed key kinds; ResourcePtr for std::shared_ptr of a Resource class; ResourceRef for ResourceRef of a Resource class. Anything else, including raw pointers, references, Handle types and TextureHandle, is Unsupported. The Component test comes before the Aggregate test.
- B24: A field of kind Unsupported is not an error in reflection. It is a compile error where a Resource class registers it (resource B-compile check).
- B25: `value_kind_of<T>` is defined only for float, int32_t, bool, Vector2, Vector3, Vector4, Color and TextureValue. Any other type is a compile error. The result for TextureValue is TexturePath.
- B26: `field_equal(a, b)` compares every reflected field, nested aggregates included, with `==`. Two NaN values are unequal, so a NaN field is always written. An EntityRef field is compared by B28.
- B27: `field_equal` and `kind_of` read reflection data only; they never call user code.
- B28: `field_equal` compares an EntityRef by its `path` text. Its `entity` is runtime state and is not compared, so two EntityRef values with the same path are equal.
- B29: A class is of kind Component only when it declares the static member `IS_COMPONENT` set to true. The member is a constant, not a field (B1). A component type with no reflected fields is valid: it has nothing to save.

## Design rules
- `annotated` has one data member: the value, public.
- Attribute structs are plain copyable structs.
- Attribute values are stored as custom data per type, field and attribute, and found by the attribute's stable id. They are not stored as entt::meta properties (ADR-024).
- The attribute name defaults to the type name in snake_case; a NAME member overrides it (B17).
- Names of attributes and of registered members are ASCII.
- Registration code lives in the .cpp of the class, never inside the class and never in another module's header.
- Path syntax: dotted names and `[index]`. One parser for code, config and resources.
- Accessors: getter `x()`, setter `x(value)`, field `x_` (ADR-018). `annotated` carries attributes only.
- Stable id type is `hashed_string::hash_type`, 32 bits by entt's default; no build define changes it (ADR-028).
- Containers use entt's traits; this module writes one only where entt has none (verify).
- The kind and value tables (B23, B25) are compile-time traits, with no run-time cost.
- `EntityRef` has exactly two members, `entity` and `path`, both public. No other member is added.
- `IS_COMPONENT` is a static constexpr member, named in upper snake case as a constant (conventions, Names).
- reflect limits: 64 fields per aggregate without P1061; enum names are searched in 0..128 by default.

## Test strategy
- doctest, one file `tests/reflection_test.cpp` (ADR-010). Compile-time checks with static_assert: B1, B2, B3, B9, B10, B23, B25.
- Runtime checks: B7, B8, B12, B13, B14, B15, B17, B18, B19, B20, B21, B22, B26, B28, B29. The open-set test (B19) uses a test-only attribute struct that the test reader does not know. B17 is tested with a struct that has NAME and one that does not.
- B22: a derived class with a base that has a private registered field; the list order is checked.
- B23: one field of each kind, including a component type (Component) and an EntityRef field (EntityRef); a raw pointer, a reference and a Handle type that give Unsupported.
- B26: field_equal on two equal aggregates with a nested aggregate, and on one with a NaN field (never equal).
- B28: two EntityRef values with the same path and different entities are equal; different paths are not.
- B29: a class with `IS_COMPONENT` true is Component; a class without it is Aggregate.
- Hash tests: known-answer vectors for hashed_string (verify entt's hash function and constants in docs/libs/entt.md); a golden table `tests/golden/stable_ids.txt` generated by an independent Python script; a static_assert that hash_type is 32 bits; a check that the names registered by the test types have no collision (B14, B20).
- Test types (an aggregate with annotated fields; a class with private state and its registration; a component type) live in `tests/`.
- No fakes: the module is in-memory data.
- Expected compile errors (a wrong member pointer type in an entt registration; a value_kind_of on an unsupported type; a Resource field of kind Unsupported) are checked by hand in spikes/reflection_stack/ until a compile-fail check exists. Open gap.
- Tests link the whole API into one executable, so size-report sees all code (docs/lifecycle.md).

## Decisions
- Global: ADR-009, ADR-010, ADR-016, ADR-018, ADR-024 (replaces ADR-017), ADR-027 (asset migrations, editor), ADR-028 (replaces ADR-019), ADR-029 (EntityRef is the file form of an entity reference), ADR-037 (field kinds of Resource classes).
- Module decision, 2026-12-27 (no ADR): the closed value kinds (ValueKind) and their use in materials (Q-036, option A) are declared here.
- Module decision, 2026-12-30 (no ADR; Q-038 A): Component and EntityRef are field kinds; `IS_COMPONENT` marks a component type; EntityRef compares by path.
- No open questions for this module.
- Before implementation: docs/libs/entt.md (docs/libs rule 10: common and reflection use entt directly). Pinned version, the property, custom and factory calls, and the hash width and function to be verified there.
