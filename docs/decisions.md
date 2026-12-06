# Decisions (ADR log)

Only global decisions are recorded here: any coding task can break them. A decision about one
module has no ADR: its rules live in its module doc (docs/modules/<name>.md).
The reasons of removed ADRs are in git history.

Index (one line per ADR, newest last):

| ID | Title | Status | Modules |
|---|---|---|---|
| ADR-003 | Ownership and smart pointers | accepted | all |
| ADR-004 | Default containers | accepted | common |
| ADR-005 | Error handling | superseded by ADR-009 | all |
| ADR-006 | Namespaces | accepted | all |
| ADR-007 | Global state: free functions, no singletons | accepted | all |
| ADR-009 | Error handling: check never traps | accepted | all |
| ADR-010 | Test framework: doctest | accepted | all |
| ADR-012 | Fixed-width integer types in arf | accepted | common, all |
| ADR-013 | Input through SDL3 on all platforms | accepted | input, platform |

Rules:
- One decision per entry. Max 15 lines per entry. Agents read this file: keep it short.
- Only global decisions. A module decision never gets an entry here (docs/chats/architecture.md, rule 9).
- The entry owns the WHY. Module and lib docs own the resulting rules.
- Options are not listed. A rejected option that someone may propose again goes to "Rejected": one line with the reason.
- When superseded: delete the entry body, keep the index line, add a one-line reason.
- Every entry here must be followed by every coding task.

---

Form of an entry and of an index line: docs/templates.md.

## ADR-003: Ownership and smart pointers

**Status:** accepted
**Context:** Many modules share objects. Asset loading is asynchronous, so a
load can finish after the owner is gone.

**Decision:**
- Preference order: value, std::unique_ptr, handle (modules/resources.md, AssetId and Handle), std::shared_ptr.
  std::weak_ptr is allowed with shared_ptr.
- T* and T& always mean "does not own".
- std:: pointer types are written directly, with no aliases.
- Third-party pointer types stay inside the module that uses them.
- C libraries are wrapped in std::unique_ptr with a custom deleter.
- How assets are owned is decided in modules/resources.md.

**Why:** Standard types need no extra code and are known to agents and the human.
**Rejected:** own or intrusive smart pointer (only useful if shared_ptr proves too slow).
**Revisit if:** profiling shows shared_ptr is a cost.

## ADR-004: Default containers

**Status:** accepted
**Context:** std::map and std::unordered_map allocate per node and are slow. Games mostly look up and iterate.

**Decision:**
- STL by default. Instead of std::map and std::unordered_map use boost::unordered_flat_map or boost::container::flat_map (verify versions and header-only status).
- Boost is allowed only as separate header-only libraries.
- Containers are reached through aliases in common, one small header per container.

**Why:** Lookup and iteration dominate; flat tables are compact and fast. std::flat_map is C++23, so C++20 needs a library.

**Rejected:** STL containers only (slow maps); ankerl::unordered_dense (one more library).

**Revisit if:** the wasm size or build time of the Boost parts breaks the budget.

## ADR-005: Error handling

Superseded by ADR-009: `check` no longer traps in any build.

## ADR-006: Namespaces

**Status:** accepted
**Amended:** 2026-11-26 (rule for types and free functions)
**Context:** Names of all modules must not clash. Some modules keep process-wide state behind free functions (ADR-007).

**Decision:**
- A type (class, struct, enum, alias) lives in `arf` if a reader (a person or an LLM), knowing its name and the list of modules, can determine or guess its owning module. Otherwise it lives in `arf::<module>`. Examples: `Handle` and `duration` in `arf`; `arf::logging::InitSettings`.
- A free function follows the same rule. A module may state in its doc that all its free functions live in `arf::<module>` (a module decision, not an ADR change).
- What a header must expose but other modules must not use lives in `arf::<module>::detail`.
- Fakes and null implementations live in the namespace of what they replace.

**Why:** Types keep short names. Functions that touch module state read better with the module name. Tests are not affected: fakes are plugged in by interfaces or by the module's setter (ADR-007).

**Rejected:** a namespace per module (longer code, awkward aliases from common); a module prefix in class names (ugly, no gain over one namespace).

**Revisit if:** name clashes between modules appear.

## ADR-007: Global state: free functions, no singletons

**Status:** accepted
**Context:** Loggers, time and the platform exist once per process. Godot-style singletons and global state hidden in functions are the two usual ways. Tests must replace them with fakes.

**Decision:**
- No singleton classes: no `instance()` or `get()` static getters.
- State that exists once per process is hidden in the module and used through free functions in `arf::<module>` (ADR-006).
- Anything that can have several instances is a class, passed by reference (a server may run several worlds in one process).
- A fake is installed through a setter function of the module. A test restores the default at its end.

**Why:** Same global state, less code, no pretence of an object. Classes stay for what can be multiplied.

**Rejected:** singleton classes (an extra layer, we have no scripting that needs them); objects passed explicitly everywhere (long parameter lists for logging and time).

**Revisit if:** resetting global state between tests becomes painful.

## ADR-009: Error handling: check never traps

**Status:** accepted
**Replaces:** ADR-005
**Context:** The editor is planned. A contract violation must reach the log where the developer sees it, without losing scene state, in every build.

**Decision:**
- No exceptions: no throw, no try/catch. The build uses -fno-exceptions.
- Outside data failures: `std::optional`, or `expected` (alias in common, verify) when the reason matters. Used up to the border with gameplay code.
- Bad input the caller cannot know beforehand (stale Handle): return empty. The module doc says so.
- A contract violation: `check` (module logging) logs and returns false in every build. It never traps and never crashes. The caller returns a safe value.
- Release wasm strips message and condition text (ARF_STRIP_MESSAGES). The return value stays the same.

**Why:** A crash in release hides where and in what state the code failed. A log entry keeps the state and shows the place in the editor log.

**Rejected:** trap in release (ADR-005; loses the state and the place of failure); exceptions (wasm cost, verify; unsafe in per-frame code).

**Revisit if:** violations are repeatedly missed because nobody reads the log, or a needed library cannot be built without exceptions (verify).

## ADR-010: Test framework: doctest

**Status:** accepted
**Context:** Module docs describe tests in "Test strategy", but no framework was chosen. Tests are written by agents from module docs and headers, so one framework must be known to all of them.

**Decision:**
- All tests use doctest. It is used as a git submodule, header-only (tag to be pinned in libs/doctest.md, verify).
- Tests check behavior only. No test checks a trap, a process exit or a crash (ADR-009).
- Build without exceptions: doctest is configured for -fno-exceptions (verify the define name).

**Why:** Chosen by the human, already connected with a test that runs. Header-only and light to compile (verify).

**Rejected:** Catch2, GoogleTest (reason not recorded; add one if known).

**Revisit if:** doctest does not build with -fno-exceptions on the pinned compilers, or test compile time becomes a bottleneck.

## ADR-012: Fixed-width integer types in arf

**Status:** accepted
**Context:** Code states the width of integers (asset ids, file formats, handles). The std:: spellings are long and would repeat in every file.

**Decision:**
- engine/common/types.h brings int8_t to int64_t, uint8_t to uint64_t, size_t, ptrdiff_t, intptr_t and uintptr_t into arf with using-declarations.
- Engine code in arf writes these names unqualified. A game that uses them writes arf:: or its own using-declaration.
- Plain int stays where the width does not matter.

**Why:** Shorter code, and one header controls the set. Using-declarations keep the std types, so there are no new types and no conversions.

**Rejected:** own integer typedefs (a second set of names for the same types); std:: spelling everywhere (verbose).

**Revisit if:** a platform needs a type that std does not provide.

## ADR-013: Input through SDL3 on all platforms

**Status:** accepted
**Closes:** Q-013
**Scope:** global
**Context:** On web, one DOM input event reached both SDL and the emscripten input callbacks on the same canvas. Counts differed: 205 duplicate matches and 195 events seen by one side only on desktop Chrome, 0 matches and 400 on one side only on Android Chrome (spike, 2026-12-02). SDL3 fullscreen returned true on Android Chrome in a touch (F5).

**Decision:**
- Keyboard, mouse, gamepad and touch input is read through SDL3 on desktop and on web.
- No emscripten input callbacks are registered for input.
- Input is pumped once per turn; where the pump call sits is open (Q-015).
- Input received during a pause is dropped by the input module (modules/input.md). It is not queued.

**Why:** One source of input on every platform, so no duplicate or missing events from two paths.
**Rejected:** B, SDL on desktop and emscripten input on web: two paths on one canvas, and the counts did not match in the spike. C, SDL on desktop and emscripten fullscreen and mouse modes on web: in one frame the emscripten request failed after SDL had entered fullscreen (F4).
**Revisit if:** SDL3 input misses events on a target browser, or the emscripten SDL3 port changes its event path.
