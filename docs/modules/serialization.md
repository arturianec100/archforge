# Module: serialization

Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Encoding and decoding of plain reflected values (scalars, strings, enums, vectors, colour, aggregates, sequences, maps) to JSON and to CBOR, with the same meaning. (confirmed)
- JSON is the text form for authored and development data. CBOR is the binary form for release data. Both are compiled into every build. The caller chooses the form. (confirmed)
- JSON library: yyjson, through its C API, with our own C++20 wrapper. CBOR library: TinyCBOR. The libraries do not convert structs; fields are mapped through reflection. (confirmed)
- 64-bit integers keep their exact value in both forms, including values above 2^53. (confirmed)
- Keys: JSON uses the serialization key (reflection B15); CBOR uses the 32-bit stable id of that key. (confirmed)
- Maps with string keys: JSON object, CBOR map with text keys. Maps with integer or enum keys: JSON object whose keys are decimal text or enum names; CBOR map with the key values. Arrays of pairs are not used. (confirmed for string keys and for no pairs; the rest default)
- Unknown fields are skipped and reported to the caller, who logs a warning. (confirmed)
- No file root. Files of Resource classes have their root, type tag and version, in the resource module (ADR-037). Serialization never checks a version or a category. (decided 2026-12-27)
- Resource references (a shared pointer to a Resource, a ResourceRef) are not encoded here. The resource module passes a reference codec for those kinds. (decided 2026-12-27)
- Polymorphic values with type tags are not part of this module. A polymorphic object is a Resource class with its tag (resource). (decided 2026-12-27)
- Errors are returned by value (expected). Overloads that write into a caller's buffer come later, as new functions. (confirmed)

## Purpose
Encodes and decodes plain reflected values and the fields of one object, in JSON and CBOR, with one set of rules. Owns SerFailure and its kinds.
It is NOT file roots, file versions and tags (resource), NOT file access (vfs), NOT the list of field kinds and value kinds (reflection), NOT Resource references (resource), NOT migrations (editor, savegame), NOT GPU binary formats (resource_formats, renderer).

## Public API
- `encode_json(value)` and `decode_json<T>(text)`: values of the plain kinds, returning text or a SerFailure. Plain kinds are those of reflection B23 except ResourcePtr, ResourceRef and Unsupported.
- `encode_cbor(value)` and `decode_cbor<T>(bytes)`: the same for CBOR.
- `ObjectWriter` (one per form): writes one object as a set of fields. The caller gives each field's reflected key and value; the caller chooses which fields to write (resource B3).
- `ObjectReader` (one per form): reads one object as a set of (key, value) pairs. The caller matches keys to its fields, reports unknown keys, and keeps defaults for missing ones (B6, B7).
- `ReferenceCodec`: an interface with a write and a read function for each reference kind (ResourcePtr, ResourceRef). Implemented by resource and passed to the object writer and reader.
- `SerFailure`: a kind (SerError, below) and the path of the failing element, as text, for example `params[2].default`.
- `SerError` (enum class): Malformed, Truncated, TypeMismatch, UnknownEnumName, InvalidKey, NonFinite, RefUnsupported.

## Consumer summary
For agents of modules that encode values or write Resource fields: resource, config, bindings, editor.
- Encode and decode plain values in either form; the same value round-trips and both forms agree (B1, B2).
- Decode returns a value or a SerFailure with a kind and a path. No partial value is returned (B8, B17).
- A field's JSON key is its serialization key and its CBOR key is a 32-bit id of that key (B3).
- Unknown fields are reported to the caller, who logs them. Decoding still succeeds (B6). Missing fields are the caller's default (B7).
- Writers write the fields the caller passes, in the order given (B10). Which fields to write is the caller's decision.
- Float NaN and infinity are rejected on encode (B9). Maps with an undecodable key fail with InvalidKey (B13).
- Resource references go through the ReferenceCodec the caller passes; without one they fail with RefUnsupported (B18).
- Encoding and decoding are pure and may run on any thread (B16).

## Threading model
Pure functions over values and bytes. No shared state and no file access. Safe from any thread. Agrees with docs/constraints.md.

## Behavior rules
- B1: For every plain kind, decode of encode of a value gives an equal value, in JSON and in CBOR.
- B2: Decoding the JSON of a value and decoding the CBOR of the same value give equal values.
- B3: A field's JSON key is its serialization key (reflection B15). Its CBOR key is the 32-bit stable id of that key (ADR-028).
- B4: removed (polymorphic values are not in this module; resource B9 covers tagged objects).
- B5: 64-bit integers keep their exact value in both forms, including values above 2^53 and the limits of int64 and uint64. (default)
- B6: An unknown field is reported to the caller through ObjectReader. Decoding of the object succeeds (confirmed).
- B7: A missing field is not an error. Serialization reports which fields were present; the caller keeps its default. (default)
- B8: Malformed input gives a SerFailure with kind Malformed, Truncated or TypeMismatch and the path of the element. It never traps and never reads past the input (confirmed).
- B9: Encoding a NaN or infinite float gives NonFinite and writes nothing (default).
- B10: The same value and the same field order give the same bytes. JSON keys are written in the order the caller passes them (default).
- B11: Floats round-trip exactly, in the shortest form that does so (default; verify with yyjson).
- B12: An enum is written by name in JSON and by value in CBOR. An unknown name gives UnknownEnumName (default).
- B13: A map key that cannot be decoded gives InvalidKey and the path of the map (default).
- B14: Sequences are arrays in both forms. A sequence is never written as an array of pairs (confirmed).
- B15: A value of the wrong kind for its field (a string where a number is expected) gives TypeMismatch with the path (default).
- B16: Encoders and decoders are pure: no file access, no global state, no version or category check (ADR-037; the version check is in resource).
- B17: A decode that fails returns no value. An encode that fails writes no bytes (default).
- B18: A ResourcePtr or ResourceRef field is handed to the ReferenceCodec. Without a codec the field gives RefUnsupported (default).
- B19: AssetId values are plain unsigned 64-bit integers (52 bits used, ADR-036). Round trip is exact in both forms.

## Design rules
- Kinds handled here: Scalar (bool, integers, float), String, Enum, Vector2, Vector3, Vector4, Color, Aggregate (through reflected_fields), Sequence, Map with string, integer or enum keys. Kinds from reflection B23 that this list does not contain are not encoded here.
- Plain value of an AssetId is an unsigned 64-bit number. Resource references in files use the resource module's form (ADR-036).
- JSON and CBOR share one walker for values. The per-form object writer and reader sit behind one interface. A shared visitor for streaming is open (Q-019).
- yyjson and TinyCBOR are used only in .cpp files of this module. No library type appears in a header.
- Numbers: JSON integers in full precision; floats in shortest exact form; NaN and infinity are rejected (B9).
- Error paths use the reflected names and indices, for example `params[2].default`.
- The module has no root object of its own. Any wrapper of a file (type tag, version, nested table) belongs to resource.

## User messages
None.

## Test strategy
doctest, one file tests/serialization_test.cpp (ADR-010). Input and output are in-memory byte buffers and strings. The reference codec is a fake that returns fixed objects.
- Round trip for sample types with every plain kind: scalars, strings, enums, vectors, colour, nested aggregates, sequences, maps with string, integer and enum keys, AssetId (B1).
- Parity: JSON and CBOR of the same value decode to equal values (B2).
- Golden files: exact JSON text and CBOR bytes of one sample (B3, B10).
- 64-bit boundaries: 2^53 + 1, int64 minimum and maximum, uint64 maximum, in both forms, as values and as map keys (B5, B19).
- Maps: string keys, integer keys and enum keys in both forms; a bad key gives InvalidKey (B13).
- Unknown field reported and decode succeeds (B6); missing field left to the caller (B7).
- Corrupt input corpus: truncated text, bad types, bad enum names, bad keys; each gives a SerFailure with a path (B8, B12, B13, B15).
- NaN and infinity on encode give NonFinite and no bytes (B9, B17).
- Float round trip (B11). Enum by name and by value (B12).
- A ResourcePtr field with the fake codec round-trips; without a codec it gives RefUnsupported (B18).
- A decode failure returns no value (B17).

## Decisions
- Global ADRs followed: ADR-028 (32-bit stable ids), ADR-012 (integer names), ADR-037 (the file root and version checks moved to resource), ADR-032 (cooked binary formats keep their reader's rule; this module encodes values only), ADR-027 (versions per type; checks in resource).
- Module decisions, 2026-12-27 (no ADR): no polymorphic values; reference codec interface; no root object of its own.
- Open: Q-004 and Q-005 (library choices, stay open until the wrappers pass B5, B12 and B3 checks), Q-019 (shared visitor for streaming; not blocking).

