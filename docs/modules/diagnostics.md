# Module: diagnostics

Max 150 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Thin wrappers over boost::stacktrace. A later move to std::stacktrace must stay possible: confirmed.
- The only API is one function, `stacktrace()`, returning the stack as text. It is the common
  denominator of all backends (weakest: emscripten): confirmed.
- Backends chosen at build time: boost (desktop), emscripten (wasm), noop (release wasm and other
  platforms): confirmed. The emscripten backend returns text only: confirmed.
- Desktop links dynamically to the system Boost and its system libbacktrace. The Boost version is
  not pinned: the Stacktrace API is stable, and the system package is used as it is: confirmed.
- Callers: `logging` (in `check`, only when ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS is defined) and
  `common` (`failEmptyCall`, which writes the text itself): confirmed.
- The module does not log, does not print, does not own `check` (ADR-009): confirmed.
- A safe path (no heap, write to a file descriptor, usable from a SIGSEGV handler) is wanted later,
  not designed now: confirmed.

## Purpose
Capture the current stack and turn it into text. Callers decide where the text goes.

## Public API
- `stacktrace()`: returns the current stack as a `std::string`. Empty on the noop backend. The text format is not fixed (B8).
- No other public names. Frame objects, capture and format are not part of the API.
  (The boost backend may allocate inside `stacktrace()`: verify.)

## Consumer summary
For agents of other modules that want a stack trace as text. Facts only; the rules below state them.
- Call `stacktrace()` to get the current stack as a string. It is empty on release wasm (B3).
- It never throws, traps or terminates; unresolved frames appear as addresses (B7).
- Do not parse the text: its format is not fixed (B8).
- Threading: runs on the calling thread; no shared state (Threading model).

## Threading model
No shared state and no locks. `stacktrace()` runs on the calling thread. Single-threaded in the
first games (docs/constraints.md). Whether the boost backend is safe to call from several threads
at once: verify.

## Behavior rules
- B1: removed (frame limit; there is no trace object).
- B2: removed (see B8).
- B3: With the noop backend, `stacktrace()` returns an empty string.
- B4: removed (addresses only without names; see B8).
- B5: removed (one frame per line is not fixed; see B8).
- B6: removed (merged into B7).
- B7: `stacktrace()` never throws, traps or terminates the program. A frame that cannot be resolved is written as its address.
- B8: The text format is not fixed. Tests check only that a test function's name appears in the text, in debug builds with names.

## Design rules
- Headers use only the standard library and arf types. Boost and emscripten types appear only in .cpp files.
- One .cpp per backend. The backend is chosen by the CMake cache variable `ARF_STACKTRACE_BACKEND`,
  allowed values `boost`, `emscripten`, `noop`. CMake checks the value and passes one define for it.
  Defaults: `boost` on desktop, `emscripten` on wasm, `noop` for release wasm (default).
- Desktop backend: target `Boost::stacktrace_backtrace`, system packages `libboost-stacktrace-dev`
  and `libbacktrace-dev` (verify names and that the target exists on Debian 13).
- Names need debug information (-g). The engine is a static library: no -rdynamic.
- Emscripten backend: `emscripten_get_callstack` with names, debug wasm only, built with source maps.

## User messages
None. The module does not show text to the player.

## Test strategy
Tests use doctest (ADR-010, to be written).
- noop backend (B3): `stacktrace()` returns an empty string. Needs a build with the noop backend (verify how CMake runs it).
- boost backend, debug build (B8): `stacktrace()` called inside a named test function returns text that contains that function's name.
- no throw (B7): `stacktrace()` called from a deep call chain returns normally.
- No fake backend is needed, because no test depends on the text format.

## Decisions
Global ADR-009 (`check` and its logging live outside this module). No module-specific ADRs.

