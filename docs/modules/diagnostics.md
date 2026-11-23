# Module: diagnostics

Max 120 lines. Contract only. Implementation details are read from code.

## Requirements (from the human)
- Thin wrappers over boost::stacktrace. A later move to std::stacktrace must stay possible: confirmed.
- Backends chosen at build time: boost (desktop), emscripten (wasm), noop (release wasm and other
  platforms): confirmed. The emscripten backend is as full as one evening allows (Q-015): confirmed.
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
- A trace: a plain value type with a fixed array of frame addresses and a count. Trivially copyable.
- `capture()`: fills a trace with the current stack. Writes only into the trace's fixed array.
- `format(trace)`: returns a `std::string`, one frame per line. The only allocating function.
  (The boost backend may allocate inside capture or format: verify.)
- `names_available()`: compile-time constant of the active backend. False when only addresses are shown.

## Threading model
No shared state and no locks. Capture and format run on the calling thread. Single-threaded in the
first games (docs/constraints.md). Whether the boost backend is safe to call from several threads
at once: verify.

## Behavior rules
- B1: `capture` stores at most 64 frames and reports how many it stored (default).
- B2: `capture` skips its own frame, so the first stored frame is the caller of `capture` (default).
- B3: With the noop backend, `capture` stores 0 frames and `format` returns an empty string.
- B4: Without names (`names_available()` is false), `format` writes addresses only (default).
- B5: `format` writes one frame per line, in capture order. An empty trace gives an empty string.
- B6: Neither `capture` nor `format` throws or traps. A frame that cannot be resolved is shown as its address.

## Design rules
- Headers use only the standard library and arf types. Boost and emscripten types appear only in .cpp files.
- One .cpp per backend. The backend is chosen by the CMake cache variable `ARF_STACKTRACE_BACKEND`,
  allowed values `boost`, `emscripten`, `noop`. CMake checks the value and passes one define for it.
  Defaults: `boost` on desktop, `emscripten` on wasm, `noop` for release wasm (default).
- Desktop backend: target `Boost::stacktrace_backtrace`, system packages `libboost-stacktrace-dev`
  and `libbacktrace-dev` (verify names and that the target exists on Debian 13).
- Names need debug information (-g). The engine is a static library: no -rdynamic.
- The frame limit is a constant in the header.

## User messages
None. The module does not show text to the player.

## Test strategy
Tests use doctest (ADR-010, to be written).
- noop backend: `capture` gives 0 frames, `format` gives an empty string (B3, B5).
- boost backend, debug build: a trace taken inside a named test function contains a frame whose name
  contains that function name. Runs only when `names_available()` is true.
- limit: a call chain deeper than 64 frames gives exactly 64 frames (B1).
- order and format (B5) need a fake backend with fixed addresses. How it is selected: Q-014.

## Decisions
ADR-009 (`check` and its logging live outside this module). Open: Q-014, Q-015.