# Module: common

**Status:** planned
Max 120 lines. Contract only. Implementation details are read from code.

## Requirements (from the human)
- Handle<Tag>: one template for runtime references, index plus generation counter: confirmed (ADR-001).
- A default-constructed Handle is invalid: confirmed.
- Handle width: the human left the choice to the chat, 32 + 32 bits (see Design rules).
- Container aliases, one small header per container: confirmed (ADR-004).
- Alias `expected` for tl::expected: confirmed (ADR-005), verify that it builds without exceptions.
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

## Purpose
Small building blocks used by all modules: Handle<Tag>, container aliases, the `expected` alias
and the string hash alias.
It is NOT the place for AssetId (module resources), for the contract check `check` (module logging),
for allocators (a later module memory) or for error enums (each module has its own, ADR-005).
It holds no logic of any module.
Other basic types: not decided yet.

## Public API
Headers: not written yet (interface-first, next topic).
- Handle<Tag>: a runtime reference to an object in some storage.
- One small header per container alias (rules: ADR-004 in docs/decisions-digest.md).
- `expected`: alias of tl::expected (verify), the only name code uses for it.
- String hash: alias `hashed_string` of entt::hashed_string.
- `move_only_function<Sig>`: a callable wrapper that may hold a move-only callable (not copyable).
- `Duration`: the one time-span type of all APIs.

## Dependencies
- **Uses:** Boost header-only parts: flat containers, small_vector, circular_buffer (verify versions, header-only
  status, build with -fno-exceptions), tl::expected (verify), entt for hashed_string only
  (verify: id width, does not own the string; there is no ADR for entt yet)
- **Used by:** all modules

## Threading model
Value types and aliases only. No shared state, no threads. Thread-safety of a container
is that of the STL or Boost type behind the alias.

## Behavior rules
- B1: A default-constructed Handle<Tag> is invalid.
- B2: Two Handles are equal only if index and generation are both equal (suggested).
- B3: Handles with different Tag are different types and do not convert to each
  other, checked at compile time (suggested).
- B4: The hash of the same string is the same at compile time and at run time (suggested).
- B5: Known strings give fixed hash values; a test holds a list of strings with their expected
  hashes, so a change of the hash function is noticed.
- B6: A default-constructed move_only_function is empty; calling an empty one is a contract violation (suggested).
- B7: A move_only_function can hold a move-only callable; moving it leaves the source empty (suggested).
- B8: A chrono duration that converts without loss (for example 1000ms) converts to Duration
  implicitly; a floating-point duration needs an explicit cast (suggested).

## Design rules
- Handle<Tag> holds an index (32 bits) and a generation counter (32 bits).
- Handle does not know whether it is stale. The storage that issues handles checks it; access
  through a stale Handle returns empty, it is not a violation (ADR-005).
- A new container alias: take the std type; if std has none, a header-only Boost type;
  if Boost has none, ask the human before adding anything else.
- Code uses the string hash only through: creation from a literal, the constexpr hash value,
  comparison. No use of the string pointer and size inside hashed_string.
- The entt version is pinned, because hashes are stored in files. If the hash function changes,
  a new type is made under the same alias; code that follows the rule above does not change.
- An alias keeps the name of the original type with its case (hashed_string, small_vector, expected).

## Test strategy
To be written by the roadmap chat.

## Decisions
ADR-001, ADR-004, ADR-005
