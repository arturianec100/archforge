# Decisions (ADR log)

Index (one line per ADR, newest last):

| ID | Title | Status | Modules |
|---|---|---|---|
| ADR-001 | Identifiers: persistent AssetId and runtime handles | accepted | common, assets |
| ADR-002 | Logging: spdlog, loggers by topic, sinks by purpose | accepted | logging, common |
| ADR-003 | Ownership and smart pointers | accepted | all |
| ADR-004 | Default containers | accepted | common |

Rules:
- One decision per entry. Max 25 lines per entry.
- The entry owns the WHY. Module and lib docs own the resulting rules.
- When superseded: delete the entry body, keep the index line, add a one-line reason.
- Every ADR has a scope. Global: it also has a block in docs/decisions-digest.md, written in the same Delta (a superseded ADR's block is replaced by the new ADR's block). Module: its rules live in docs/modules/<name>.md and there is no digest block. Classification rule: docs/chats/architecture.md, rule 12.

---

## ADR-NNN: <title>

**Status:** accepted | superseded by ADR-NNN | rejected
**Date:** YYYY-MM-DD
**Closes:** Q-NNN (or "none")
**Affects:** <modules/<name>.md, libs/<name>.md, constraints.md>
**Scope:** global | module <name>

**Context:** <2-4 lines: what problem forced the decision>

**Options considered:**
- <A>: <one line pro/con>
- <B>: <one line pro/con>

**Decision:** <1-3 lines, imperative>

**Why:** <2-4 lines, tied to constraints or vision>

**Consequences:** <what becomes easier, what becomes harder; docs that must change>

**Revisit if:** <observable condition, or "never">

## ADR-001: Identifiers: persistent AssetId and runtime handles

**Status:** accepted
**Date:** 2026-11-13
**Closes:** none
**Affects:** modules/common.md, modules/assets.md (both to be created)

**Context:** Assets need an ID that is stored in files and never changes, and a
fast reference at run time. JS and JSON tools keep integers exactly only below 2^53.

**Options considered:**
- 53 random bits: simple, but no order by creation time.
- UUID v7 (128 bits): a standard, but twice the size.
- Hash of the path: the ID changes when a file is renamed.
- Unix seconds + counter in 53 bits: sortable by creation time, fits the JS limit.

**Decision:**
- AssetId is a wrapper class over one integer below 2^53: 32 bits Unix seconds
  (no custom epoch), 20 bits counter, 1 bit reserved. Value 0 means "no asset".
- An AssetId is generated only when an asset is created (in the editor). It never
  changes and is not tied to a path.
- The counter starts at a random value in each new second. The editor also checks
  that the new ID is not used in the project.
- There is one AssetId type for all assets. The asset type is checked at run time,
  not at every use: when a scene is loaded or saved, only its direct asset
  references are checked (nested scenes are not checked recursively).
- A runtime handle is an index plus a generation counter, one template Handle<Tag>.

**Why:** Two people or branches creating an asset in the same second are the only
realistic collision, and the random start makes it about 1 in 1 million.
The file holds only a number, so the asset type cannot be checked by the compiler.

**Consequences:** modules/assets.md gets a behavior rule for the type check.
Time comes from the clock module (fake clock in tests).

**Revisit if:** assets start to be created in bulk or on several machines at once.

## ADR-002: Logging

**Status:** accepted
**Date:** 2026-11-13
**Closes:** none
**Affects:** libs/spdlog.md, modules/logging.md (to be created)

**Context:** Many modules log. Release builds must not pay for debug output.
**Options considered:**
- Own facade over spdlog: easy to fake, but one more layer.
- spdlog used directly: simpler, code depends on spdlog.
- Loggers by destination: modules would know about the environment.
- Loggers by topic, sinks by destination: modules stay independent.
**Decision:**
- spdlog is used directly, no facade.
- Loggers by topic: main (anything else), assets, engine, game, network
  (network is not needed in the first game).
- Sinks by destination: browser console (web), an error file next to the
  executable, a detailed file for developer or LLM analysis, an in-memory ring
  buffer (tests), later the editor output widget and an in-game console.
- A separate detailed (verbose) default logger exists in every build.
- Trace, debug and info calls go through macros with a compile-time level,
  rest calls go through suitable logger object. In release, trace, debug
  and info are removed; warn, err and critical stay.
- The module logging creates and configures all loggers and sinks. Modules
  only use them.
**Why:** Modules do not know where output goes. Compile-time removal means the
arguments are not evaluated.
**Consequences:** libs/spdlog.md holds the level list and usage rules.
**Revisit if:** spdlog is too big for the wasm budget (needs a spike).

## ADR-003: Ownership and smart pointers

**Status:** accepted
**Date:** 2026-11-13
**Closes:** none
**Affects:** docs/conventions.md, modules/assets.md (to be created)

**Context:** Many modules share objects. Asset loading is asynchronous, so a
load can finish after the owner is gone.

**Options considered:**
- Standard pointers, handles for resources: no extra code, handles detect stale refs.
- Own or intrusive smart pointer: only useful if shared_ptr proves too slow.

**Decision:**
- Preference order: value, std::unique_ptr, handle (ADR-001), std::shared_ptr.
  std::weak_ptr is allowed with shared_ptr.
- T* and T& always mean "does not own".
- std:: pointer types are written directly, with no aliases.
- Third-party pointer types stay inside the module that uses them.
- C libraries are wrapped in std::unique_ptr with a custom deleter.
- How assets are owned is decided in modules/assets.md.

**Why:** Standard types need no extra code and are known to agents and the human.
**Consequences:** conventions.md gets an "Ownership" section with these rules.
**Revisit if:** profiling shows shared_ptr is a cost.

## ADR-004: Default containers

**Status:** accepted
**Date:** 2026-11-13
**Closes:** none
**Affects:** modules/common.md (to be created)

**Context:** std::map and std::unordered_map allocate per node and are slow. Games mostly look up and iterate.

**Options considered:**
- STL containers only: no dependency, slow maps.
- Boost header-only parts: fast flat containers, big dependency tree.
- ankerl::unordered_dense or similar: small, one more library.

**Decision:**
- STL by default. Instead of std::map and std::unordered_map use boost::unordered_flat_map or boost::container::flat_map (verify versions and header-only status).
- Boost is allowed only as separate header-only libraries.
- Containers are reached through aliases in common, one small header per container.

**Why:** Lookup and iteration dominate; flat tables are compact and fast. std::flat_map is C++23, so C++20 needs a library.

**Consequences:** common gets one header per container alias.

**Revisit if:** the wasm size or build time of the Boost parts breaks the budget.
