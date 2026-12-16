# Module: common

Max 150 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Handle<Tag>: one template for runtime references, index plus generation counter: confirmed.
- A default-constructed Handle is invalid: confirmed.
- Handle width: the human left the choice to the chat, 32 + 32 bits (see Design rules).
- Container aliases, one small header per container: confirmed (ADR-004).
- Alias `expected` for tl::expected: confirmed (ADR-009), verify that it builds without exceptions.
- String hash: an alias of entt::hashed_string, computed at compile time: confirmed.
  Start with the bare hash (no name table). A switch later to a hash plus a name table with
  reverse lookup, in debug and editor only (like StringName), must stay possible: confirmed.
- Hash width: 32 bits, entt's default; no build define changes it (ADR-028): confirmed.
- Source and debug assets keep names as strings. A release build converts them to hashes: confirmed.
- Hashes may be stored in scenes, save files and the network: confirmed. The engine has no outside
  users, so there is no stability guarantee and no migration tables for now: confirmed.
- An alias keeps the name of the original library type, with its case: confirmed. The hash alias
  is `hashed_string`. The literal _hs is our own operator in the project namespace, which calls
  the alias (not `using namespace entt::literals`): confirmed. Namespace: arf (ADR-006).
- Alias of boost::container::small_vector: confirmed.
- Alias of boost::circular_buffer (ring buffer): confirmed, verify. std::bitset is used directly.
  The alias of boost::dynamic_bitset is added now, for the action state of input (2026-12-09): confirmed in chat.
- std::string_view, std::span and std::string are used directly, no alias: confirmed.
- Order for a container: std, then Boost, otherwise ask the human: confirmed.
- Allocators (frame arena, pool per type, lazy init) are not in common: confirmed. They go to a
  later module memory, planned for the last phase before the first game.
- Callback type: `move_only_function<Signature>` in common, a small own polyfill that may later
  become an alias of std::move_only_function (C++23), see Polyfills in conventions.md: confirmed.
- Time span: moved to module clock (`duration`, see docs/modules/clock.md): confirmed.
- `failEmptyCall` (B6) takes its stack trace from module diagnostics and writes the text itself.
  Its message and its trap stay here: confirmed.
- Fixed-width integer types int8_t to int64_t, uint8_t to uint64_t, size_t, ptrdiff_t, intptr_t and
  uintptr_t, in arf through `common/types.h` (ADR-012): confirmed.
- AssetId: stored in files, never changes, not tied to a path. Moved here from module resources: confirmed.
  52 bits, below 2^52 (confirmed).
- The engine (not only the editor) creates AssetIds: confirmed.
- AssetId generation reads the time from module clock, and only one .cpp file of common includes
  clock. No header of common includes clock: confirmed.
- Reference type checks at scene load and save are not in common. They belong to scene_loader: confirmed.
- common does not depend on logging. Anything that must be logged is logged by the caller: confirmed.
- The index file of used AssetIds is owned by scene_loader, not common: confirmed.
- If more than 2^20 AssetIds are asked for within one second, AssetId::generate() returns 0:
  confirmed by the human; replaces an earlier "wait for the next second" that was not
  implementable without an event loop.
- `fixed_string<N>`, a string literal as a non-type template parameter, lives in common. It is used by
  NamedAction (input) and by reflection: confirmed (2026-12-09).
- `fixed_string` is a verbatim copy of an MIT library (unterumarmung/fixed_string, tag v0.1.1), not a
  submodule. Our code only adds a using-declaration in `arf`. Our contract uses only the subset in
  docs/libs/fixed_string.md: confirmed (2026-12-09).

## Purpose
Small building blocks used by all modules: Handle<Tag>, container aliases, the `expected` alias,
the string hash alias, AssetId and `fixed_string`. It also holds `failEmptyCall`, the one trap of the
engine's own contract (B6). It is NOT the place for the contract check `check` (module logging), for allocators
(a later module memory), for the time span (module clock), for scene reference checks or the index
file of AssetIds (module scene_loader), or for error enums (each module has its own, ADR-009).
It holds no logic of any module.

## Public API
Headers in engine/common/ (layout and names: docs/conventions.md):
- handle.h: Handle<Tag>, a runtime reference to an object in some storage.
- unordered_flat_map.h, flat_map.h, small_vector.h, circular_buffer.h: one container alias each
  (rules: ADR-004). A new alias is a new header.
- dynamic_bitset.h: alias `dynamic_bitset` of boost::dynamic_bitset<> (ADR-004, header-only; verify).
  Used by input for action state.
- expected.h: `expected`, `unexpected`, `make_unexpected` from tl (verify), the only names code uses.
- hashed_string.h: alias `hashed_string` of entt::hashed_string and the literal `_hs`.
- move_only_function.h, move_only_function.cpp: `move_only_function<R(Args...)>`, a callable
  wrapper for move-only callables.
- asset_id.h: class `AssetId`, one integer below 2^52. Value 0 means "no asset".
  Static member function `AssetId::generate()` returns a new AssetId (B13, B16).
- asset_id.cpp: the only file of common that includes clock.
- types.h: fixed-width and size integer types of arf (ADR-012). Only using-declarations, no code.
- fixed_string_upstream.hpp: the verbatim copy of the library header (conventions.md, third-party copies).
  Not edited by us. Namespace `fixstr`.
- fixed_string.hpp: `arf::fixed_string`, a using-declaration of `fixstr::fixed_string`. No code of its own.

## Consumer summary
For agents of other modules that call common. Facts only; the rules below state them.
- `Handle<Tag>`: a runtime reference to an object in a storage. Default-constructed is invalid (B1).
  Equal only if index and generation both match (B2). Handles of different Tag do not convert (B3).
  A stale handle gives empty from the storage, not a violation (Design rules).
- `AssetId`: the persistent reference to an asset. Value 0 means "no asset" (B12). A generated id
  is never 0 except after the fallback of B16 (B13, B16). Runtime code holds `Handle<Tag>`, not `AssetId`
  (Design rules).
- `AssetId::generate()`: returns 0 when more than 2^20 ids are asked for within one second (B16).
  Correct code does not reach this; do not rely on the value being unique in that case.
- Container, `expected` and `hashed_string` aliases: use them as the std or Boost type they name (Public API).
- `dynamic_bitset`: the Boost type under a name of ours; the same operations as boost::dynamic_bitset<>.
- `hashed_string` and `_hs`: the hash of a string is the same at compile time and at run time (B4).
  The hash is 32 bits (ADR-028).
- `move_only_function<R(Args...)>`: calling an empty one traps; check it is not empty first (B6).
  Moving it leaves the source empty (B7).
- `arf::fixed_string<N>`: usable as a non-type template parameter; converts implicitly to
  `std::string_view` and has `size()` (B18). Two values with equal content are the same type (B19).
  Only the subset in docs/libs/fixed_string.md is part of the contract.
- Threading: value types and aliases only, no shared state. Container thread-safety is that of the
  underlying STL or Boost type. `failEmptyCall` runs on the calling thread.

## Threading model
Value types and aliases only. No shared state, no threads. Thread-safety of a container
is that of the STL or Boost type behind the alias. `failEmptyCall` runs on the calling thread.
`AssetId::generate()` is safe to call from one thread at a time; the first games are single-threaded
(docs/constraints.md).

## Behavior rules
- B1: A default-constructed Handle<Tag> is invalid.
- B2: Two Handles are equal only if index and generation are both equal (suggested).
- B3: Handles with different Tag are different types and do not convert to each
  other, checked at compile time (suggested).
- B4: The hash of the same string is the same at compile time and at run time (suggested).
- B5: Known strings give fixed hash values; a test holds a list of strings with their expected
  hashes, so a change of the hash function is noticed.
- B6: A default-constructed move_only_function is empty. Calling an empty one is a violation of
  the caller. The call always traps; it is never undefined behavior and never returns a value.
  Before the trap, `failEmptyCall` writes a message to stderr, flushed. Debug build: the message
  is followed by a stack trace from module diagnostics (`stacktrace()`). Release: the message
  and the trap only (see Design rules for the exact text rule). This is the only trap in the engine;
  `check` never traps (ADR-009).
- B7: A move_only_function can hold a move-only callable; moving it leaves the source empty (suggested).
- B8: removed (moved to module clock as B8).
- B9: A Handle with generation 0 is invalid, whatever its index (suggested).
- B10: Handle<Tag> is trivially copyable and takes 8 bytes (suggested).
- B11: Handles of one Tag are ordered (index, then generation) and work as keys of the container
  aliases (suggested, verify boost::hash finds hash_value).
- B12: A default-constructed AssetId is 0, which means "no asset" (suggested).
- B13: A generated AssetId is never 0, except when B16 applies (suggested).
- B14: Two AssetIds generated within the same second are different, as long as B16 does not apply (suggested).
- B15: Equal AssetIds have equal values; copying an AssetId gives an equal one (suggested).
- B16: If more than 2^20 AssetIds are generated within one second, `AssetId::generate()` returns 0
  (confirmed by the human). It does not wait, does not fail and does not trap.
- B17: A default-constructed `arf::fixed_string` holds the empty string: `size() == 0` (default).
- B18: `arf::fixed_string<N>` converts implicitly to `std::string_view` with the same content; `size()`
  is the length without the terminator, which is N (default).
- B19: Two `arf::fixed_string` values with equal content are the same type (default; the rule for
  non-type template parameters).
- Moved out of common: the resources rules B4–B7 (type check of scene references, skip with
  warning, keep the id on save) now belong to scene_loader. Their IDs are not reused here.

## Design rules
- Handle<Tag> holds an index (32 bits) and a generation counter (32 bits).
- Handle does not know whether it is stale. The storage that issues handles checks it; access
  through a stale Handle returns empty, it is not a violation (ADR-009).
- A new container alias: take the std type; if std has none, a header-only Boost type;
  if Boost has none, ask the human before adding anything else.
- Code uses the string hash only through: creation from a literal, the constexpr hash value,
  comparison. No use of the string pointer and size inside hashed_string.
- The entt version is pinned, because hashes are stored in files. If the hash function changes,
  a new type is made under the same alias; code that follows the rule above does not change.
- An alias keeps the name of the original type with its case (hashed_string, small_vector, expected).
- Handle: default-constructed means index 0, generation 0. A storage starts generations at 1.
- Container, expected and hashed_string aliases are using-declarations, not wrappers: same template,
  same defaults.
- The literal `_hs` lives in `arf::literals`, an inline namespace of arf.
- move_only_function: only the plain signature R(Args...) and a non-const operator(); no allocator.
  Storage: small buffer of 3 pointers; larger, over-aligned or not nothrow-movable callables on
  the heap (default).
- Type erasure lives in the non-template class `arf::detail::MoveOnlyStorage` (the .cpp); the
  template in the header is a thin wrapper over it.
- The trap of B6 is `arf::detail::failEmptyCall()` in the .cpp. Its stack trace comes only from
  module diagnostics (`stacktrace()`); common does not call backtrace or emscripten APIs itself.
  The message goes to stderr directly, not through logging (logging depends on common).
  Debug is `!defined(NDEBUG)` (default). Release prints the message only if it is compiled with the
  same string rules as ARF_STRIP_MESSAGES (default: the message is kept in desktop release, stripped on release wasm).
- AssetId layout in one 52-bit integer: 32 bits Unix seconds (no custom epoch), 20 bits counter.
  Total below 2^52.
- The counter starts at a random value in each new second. The random source is std::random_device (default).
- When the counter is exhausted within one second, `AssetId::generate()` returns 0 (B16) and does not
  advance the counter.
- The time for AssetId comes from clock, read only in asset_id.cpp (see Public API).
- One AssetId type for all assets. The asset type is not part of the ID.
- The set of used AssetIds is kept in an index file, so the engine works without the editor.
  The file is owned by scene_loader; common neither reads nor writes it.
  Format (default for now): one CBOR file with an array of uint64 (depends on Q-005).
- Boost and tl::expected build with -fno-exceptions (verify). Boost may need our own
  boost::throw_exception; who defines it: not decided.
- Module dependencies (modules/README.md): common depends on diagnostics for B6, and on clock only
  through asset_id.cpp. clock depends on common, so the module graph has a cycle; no header cycle exists.
- Libraries (lib docs are to be written; verify all): the Boost parts are header-only, check the versions;
  tl::expected; entt for hashed_string only (32-bit id width, ADR-028; it does not own the string).
- `arf::fixed_string` is the library's class unchanged. We add nothing to it and use only the subset in
  docs/libs/fixed_string.md. If the copy fails B17–B19 or the checks in that card, the module doc changes,
  not the copy.

## Test strategy
Tests use doctest (ADR-010) in `tests/common_test.cpp`. No fakes are needed for the value types
and aliases. The clock used by AssetId is the real one; a test checks only the layout and the rules,
not the actual time.
- Handle: default-constructed is invalid (B1, B9); equality by index and generation (B2);
  Handles of different Tag do not convert, checked with static_assert on type traits (B3);
  size 8 bytes and trivially copyable via static_assert (B10); ordering and use as keys in the
  container aliases (B11).
- hashed_string: compile-time and run-time hash of one string match (B4); a fixed list of strings
  with expected hash values catches a change of the hash function (B5).
- move_only_function: a default-constructed one reports empty (B6, checked by `empty()` only;
  calling it is not tested because it traps and ADR-010 forbids testing traps); moving a
  move-only callable leaves the source empty (B7).
- AssetId: default is 0 (B12); 100 values from `AssetId::generate()` are non-zero (B13) and pairwise
  different in the same second (B14); equality and copy (B15); a static_assert that the value
  fits in 52 bits.
- B16 is not tested: its trigger depends on wall time (2^20 calls within one second), so a test
  would be flaky. It is covered by the rule only.
- Container aliases: a compile-time test that each alias names the expected type, including `dynamic_bitset`.
- fixed_string: `static_assert` that a literal is usable as a template argument (B19); default value
  size is 0 (B17); conversion to `std::string_view` and `size()` checked at compile time (B18).
  No test calls any member outside the subset in docs/libs/fixed_string.md.

## User messages
None.

## Decisions
Global ADR-004, ADR-009, ADR-012, ADR-028. No module-specific ADRs.
