# Module: common

Max 120 lines. Contract only. Implementation details are read from code.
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
- Source and debug assets keep names as strings. A release build converts them to hashes: confirmed.
- Hashes may be stored in scenes, save files and the network: confirmed. The engine has no outside
  users, so there is no stability guarantee and no migration tables for now: confirmed.
- An alias keeps the name of the original library type, with its case: confirmed. The hash alias
  is `hashed_string`. The literal _hs is our own operator in the project namespace, which calls
  the alias (not `using namespace entt::literals`): confirmed. Namespace: arf (ADR-006).
- Alias of boost::container::small_vector: confirmed.
- Alias of boost::circular_buffer (ring buffer): confirmed, verify. std::bitset is used directly.
  An alias of boost::dynamic_bitset is added when the first module needs it: confirmed.
- std::string_view, std::span and std::string are used directly, no alias: confirmed.
- Order for a container: std, then Boost, otherwise ask the human: confirmed.
- Allocators (frame arena, pool per type, lazy init) are not in common: confirmed. They go to a
  later module memory, planned for the last phase before the first game.
- Callback type: `move_only_function<Signature>` in common, a small own polyfill that may later
  become an alias of std::move_only_function (C++23), see Polyfills in conventions.md: confirmed.
- Time span: alias `Duration` of `std::chrono::duration<int64_t, std::nano>` (int64 nanoseconds,
  range about 292 years each way): confirmed. How the inspector and saves show or edit it: not decided.
- `failEmptyCall` (B6) takes its stack trace from module diagnostics and writes the text itself.
  Its message and its trap stay here: confirmed.
- Fixed-width integer types int8_t to int64_t, uint8_t to uint64_t, size_t, ptrdiff_t, intptr_t and
  uintptr_t, in arf through `common/types.h` (ADR-012): confirmed.

## Purpose
Small building blocks used by all modules: Handle<Tag>, container aliases, the `expected` alias
and the string hash alias. It also holds `failEmptyCall`, the one trap of the engine's own contract (B6).
It is NOT the place for AssetId (module resources), for the contract check `check` (module logging),
for allocators (a later module memory) or for error enums (each module has its own, ADR-009).
It holds no logic of any module.
Other basic types: not decided yet.

## Public API
Headers in engine/common/ (layout and names: docs/conventions.md):
- handle.h: Handle<Tag>, a runtime reference to an object in some storage.
- unordered_flat_map.h, flat_map.h, small_vector.h, circular_buffer.h: one container alias each
  (rules: ADR-004). A new alias is a new header.
- expected.h: `expected`, `unexpected`, `make_unexpected` from tl (verify), the only names code uses.
- hashed_string.h: alias `hashed_string` of entt::hashed_string and the literal `_hs`.
- move_only_function.h, move_only_function.cpp: `move_only_function<R(Args...)>`, a callable
  wrapper for move-only callables.
- duration.h: `Duration`, the one time-span type of all APIs.
- types.h: fixed-width and size integer types of arf (ADR-012). Only using-declarations, no code.

## Consumer summary
For agents of other modules that call common. Facts only; the rules below state them.
- `Handle<Tag>`: a runtime reference to an object in a storage. Default-constructed is invalid (B1).
  Equal only if index and generation both match (B2). Handles of different Tag do not convert (B3).
  A stale handle gives empty from the storage, not a violation (Design rules).
- Container, `expected` and `hashed_string` aliases: use them as the std or Boost type they name (Public API).
- `hashed_string` and `_hs`: the hash of a string is the same at compile time and at run time (B4).
- `move_only_function<R(Args...)>`: calling an empty one traps; check it is not empty first (B6).
  Moving it leaves the source empty (B7).
- `Duration`: the one time-span type. A lossless chrono duration converts implicitly (B8).
- Threading: value types and aliases only, no shared state. Container thread-safety is that of the
  underlying STL or Boost type. `failEmptyCall` runs on the calling thread.

## Threading model
Value types and aliases only. No shared state, no threads. Thread-safety of a container
is that of the STL or Boost type behind the alias. `failEmptyCall` runs on the calling thread.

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
- B8: A chrono duration that converts without loss (for example 1000ms) converts to Duration
  implicitly; a floating-point duration needs an explicit cast (suggested).
- B9: A Handle with generation 0 is invalid, whatever its index (suggested).
- B10: Handle<Tag> is trivially copyable and takes 8 bytes (suggested).
- B11: Handles of one Tag are ordered (index, then generation) and work as keys of the container
  aliases (suggested, verify boost::hash finds hash_value).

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
- Boost and tl::expected build with -fno-exceptions (verify). Boost may need our own
  boost::throw_exception; who defines it: not decided.
- Dependencies (modules/README.md): common depends on diagnostics for B6 only.
- Libraries (lib docs are to be written; verify all): the Boost parts are header-only, check the versions;
  tl::expected; entt for hashed_string only (id width, it does not own the string).

## Test strategy
To be written by the architecture chat.

## Decisions
Global ADR-004, ADR-009, ADR-012. No module-specific ADRs.

