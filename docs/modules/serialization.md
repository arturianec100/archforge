# Module: serialization

Max 150 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Encoding and decoding of reflected types to JSON and to CBOR, with the same semantics. (confirmed)
- JSON is the text format for authored and development data. CBOR is the binary format for shipped data.
  Both are compiled into every build; the caller chooses the format. (suggested by chat)
- JSON library: yyjson, used through its C API. Our C++20 wrapper adds ranges over arrays and objects.
  The library does not provide struct <-> JSON conversions; we map fields through reflection. (confirmed)
- CBOR library: TinyCBOR. (confirmed)
- 64-bit integers keep their exact value in JSON (written as numbers, read exactly; checked at library
  choice). Reason: AssetId and other 64-bit values exceed 2^53. (confirmed)
- Field keys: JSON uses the serialization key (reflection B15); CBOR uses its 32-bit stable id. (confirmed)
- Structs: JSON object with string keys; CBOR map with uint32_t keys (the stable id of each field). (confirmed)
- Maps with string keys: JSON object; CBOR map with text keys. (default)
- Arrays of pairs are not used. (confirmed)
- Type tags of polymorphic values: JSON uses the registered type name, CBOR uses its 32-bit stable id. (confirmed)
- Unknown fields are logged as a warning and skipped; they are not kept. (confirmed)
- Versions are kept per data category: assets (scenes and prefabs are assets), saves, settings. Each file
  root holds one integer version of its category. (confirmed)
- This module has no migration code. Asset migrations live in the editor (ADR-027); save migrations live in
  savegame. (confirmed)
- Errors are returned by value (expected). Overloads that write into a caller's buffer come later, as new
  functions; existing calls do not change. (confirmed)

## Purpose
Turns reflected values into JSON or CBOR text and bytes, and back, with one error type and one file root
format. Serves config, scene_loader, savegame, cooker and the editor.
NOT: the type description (reflection), file access (vfs), migrations (editor for assets, savegame for
saves), GPU binary layouts (resource_formats).

## Public API
- Encode and decode for JSON and for CBOR. Encode of a reflected value returns text or bytes. Decode takes
  text or bytes and returns the value, or an error.
- File root: an object (JSON) or a map (CBOR) with three entries: category, version, data. Their keys are
  the stable ids in CBOR and names in JSON, as for any struct (B3).
- Category: an enum class of the data categories (assets, saves, settings). Version: one integer per category,
  owned by the caller that uses the category.
- SerError: an enum class of error kinds (B9), plus the path of the failing element as text.
- Range wrapper (internal to the module, no yyjson or TinyCBOR type in any header of other modules).

## Consumer summary
- Encode and decode take reflected types; the same value round-trips in JSON and in CBOR (B1, B2).
- Decode returns expected. On error, SerError gives a kind and the path of the failing element (B9).
- A file root with another category or version fails with an error and gives no partial value (B8).
- Unknown fields are skipped with a logged warning (B6). Missing fields keep their default value (B7).
- 64-bit integers keep their exact value in both formats (B5).
- Maps decode to maps with the same keys and values in both formats (B14).
- Handle<Tag> and raw pointers cannot be serialized. References between objects are the caller's job.
- Calls are pure. Types must be registered at startup (reflection B8). Safe from any thread after startup.

## Threading model
Pure functions with no shared state. Safe to call from any thread once reflection registration has
finished at startup. Agrees with docs/constraints.md.

## Behavior rules
- B1: For every reflected type, decode(encode(v)) equals v, in JSON and in CBOR.
- B2: Decoding the JSON of v and decoding the CBOR of v give equal values.
- B3: The JSON key of a struct field is its serialization key; the CBOR key is the 32-bit stable id of that key.
- B4: A polymorphic value is written as its type tag and its data. The JSON tag is the registered name, the
  CBOR tag is the 32-bit stable id of that name. An unknown tag gives SerError kind UnknownType.
- B5: 64-bit integers keep their exact value in both formats, including values above 2^53 and the limits
  of int64 and uint64. (default)
- B6: An unknown field is logged as a warning and skipped. The decode succeeds. (confirmed)
- B7: A missing field keeps the default value of its member. It is not an error. (default)
- B8: The file root is checked first: category and version. A mismatch gives SerError kind CategoryMismatch
  or VersionMismatch. No data is read and no partial value is returned.
- B9: Malformed input gives an error with a kind and a path. It never traps and never reads past the input.
- B10: Encoding a non-finite float gives SerError kind NonFinite and writes nothing. (default)
- B11: The same value gives the same bytes. JSON keys are written in declaration order. (default)
- B12: Floats round-trip exactly in JSON (shortest exact representation). Verified at library choice.
- B13: An enum is written by name in JSON and by value in CBOR. An unknown name gives SerError kind
  UnknownEnumName. (default)
- B14: A map key that cannot be decoded gives SerError kind InvalidKey and the path of the map. (default)

## Design rules
- Types are described only by reflection; this module adds no registration of its own.
- AssetId is written as an unsigned 64-bit integer. Only 52 bits are used (common, AssetId).
- std::variant is written like a polymorphic value, with a tag for each alternative. (default)
- Sequences are arrays in both formats.
- A struct is a JSON object with its serialization keys and a CBOR map with uint32_t keys (B3).
- A map with string keys is a JSON object and a CBOR map with text keys. (default)
- A map with another key type: in JSON an object whose keys are the decimal text of the integer, or the
  enum name for an enum key; in CBOR a map with keys of the same type (an enum key is its value). (default)
- Maps are never written as arrays of pairs.
- The root keys are category, version, data, in this order.
- The caller owns the version constants of its category. This module writes and checks them only.
- The data of a file is read only after its root passes (B8).
- yyjson and TinyCBOR are used only inside the .cpp files of this module.

## User messages
None.

## Test strategy
doctest, one file tests/serialization_test.cpp (ADR-010). Input and output are in-memory byte buffers and
strings; no vfs and no fakes beyond a logging sink that records messages (the in-memory sink of logging;
its name is in logging.md when written).
- Round trip for sample types with every field kind: scalars, strings, enums, nested structs, sequences,
  maps, a polymorphic value, AssetId (B1).
- Parity: JSON and CBOR of the same value decode to equal values (B2).
- Golden files: the exact JSON text and CBOR bytes of one sample (B3, B11), updated only by a deliberate step.
- 64-bit boundaries: 2^53 + 1, int64 min and max, uint64 max, in both formats, as values and as map keys (B5).
- Maps: string keys, integer keys and enum keys, in both formats; a bad key gives InvalidKey (B14).
- Unknown and missing fields: the warning is recorded and the default is kept (B6, B7).
- Root mismatch: wrong category and wrong version give the right kind and no value (B8).
- Corrupt input corpus: truncated text, bad types, bad tags, bad enum names, bad keys; each gives an error with a path (B9).
- Non-finite floats (B10), float round trip (B12), enum by name and value (B13).
- Type tags: known and unknown (B4).

## Decisions
- Global: ADR-027 (asset versions and migration chain, editor only), ADR-028 (32-bit stable ids; replaces ADR-019).
- Open: Q-019 (streaming visitor), blocks a later streaming API only. Does not block this contract.
