# Module: common

**Status:** planned
Max 120 lines. Contract only. Implementation details are read from code.

## Requirements (from the human)
- Handle<Tag>: one template for runtime references, index plus generation counter: confirmed (ADR-001).
- A default-constructed Handle is invalid: confirmed.
- Handle width: the human left the choice to the chat, 32 + 32 bits (see Design rules).
- Container aliases, one small header per container: confirmed (ADR-004).
- Alias `expected` for tl::expected: confirmed (ADR-005), verify that it builds without exceptions.

## Purpose
Small building blocks used by all modules: Handle<Tag>, container aliases and the `expected` alias.
It is NOT the place for AssetId (module resources), for the contract check `check` (module logging)
or for error enums (each module has its own, ADR-005). It holds no logic of any module.
Other basic types: not decided yet.

## Public API
Headers: not written yet (interface-first, next topic).
- Handle<Tag>: a runtime reference to an object in some storage.
- One small header per container alias (rules: ADR-004 in docs/decisions-digest.md).
- `expected`: alias of tl::expected (verify), the only name code uses for it.

## Dependencies
- **Uses:** Boost header-only parts for flat containers (verify versions and header-only status),
  tl::expected (verify)
- **Used by:** all modules

## Threading model
Value types and aliases only. No shared state, no threads. Thread-safety of a container
is that of the STL or Boost type behind the alias.

## Behavior rules
- B1: A default-constructed Handle<Tag> is invalid.
- B2: Two Handles are equal only if index and generation are both equal (suggested).
- B3: Handles with different Tag are different types and do not convert to each
  other, checked at compile time (suggested).

## Design rules
- Handle<Tag> holds an index (32 bits) and a generation counter (32 bits).
- Handle does not know whether it is stale. The storage that issues handles checks it; access
  through a stale Handle returns empty, it is not a violation (ADR-005).

## Test strategy
To be written by the roadmap chat.

## Decisions
ADR-001, ADR-004, ADR-005
