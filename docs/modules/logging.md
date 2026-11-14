# Module: logging

**Status:** planned
Max 120 lines. Contract only. Implementation details are read from code.

## Requirements (from the human)
- Modules do not know where output goes: confirmed (ADR-002).
- Release builds do not pay for trace, debug and info output: confirmed (ADR-002).
- spdlog is used directly, no own facade: confirmed (ADR-002).
- Output sinks: browser console (web), error file next to the executable, detailed
  file for developer or LLM analysis, in-memory ring buffer (tests): confirmed (ADR-002).
- Later: editor output widget and in-game console: confirmed (ADR-002).
- The contract check `check` (ADR-005) lives in this module: confirmed. Macro or function: not decided.

## Purpose
Creates and configures all loggers and sinks of the project. Other modules only use them.
This doc also holds the rules for using spdlog: the library is hidden inside this module.
It also owns the contract check `check` and the replaceable handler of violations
(ADR-005), because in debug a failed check writes a detailed log.
It does not decide what other modules log.

## Public API
Header: not written yet (interface-first, planned as the next topic).
- Loggers by topic: main (anything else), resources, engine, game, network
  (network is not needed in the first game).
- Macros for trace, debug and info calls with a compile-time level.
- warn, err and critical are called on the logger object.
- An initialization step creates all loggers and sinks. Who calls it is decided with the header.
- `check`: the contract check of ADR-005 (name is a placeholder, a macro or a function is decided
  with the header). It uses the replaceable handler of violations: one global function.

## Dependencies
- **Uses:** [common](common.md), spdlog (source and pinned version not set yet)
- **Used by:** all modules

## Threading model
Single-threaded in the first games (docs/constraints.md). The module creates no threads and
uses no async mode. Which threads may call it in a multithreaded design: not decided.

## Behavior rules
- B1: In a release build, trace, debug and info calls compile to nothing and their
  arguments are not evaluated.
- B2: In a release build, warn, err and critical calls still produce output.
- B3: A detailed (verbose) default logger exists in every build, release included.
- B4: In a debug build, a failed `check` logs the message, file and line in detail, returns the
  fallback value from the enclosing function and the program goes on (suggested).
- B5: In a release desktop build, a failed `check` writes file:line to the error file, shows the
  player a message that explains the cause, then crashes (suggested).
- B6: In a release wasm build, a failed `check` crashes silently, and its message string is not
  compiled into the binary (suggested).
- B7: The handler of violations is replaceable by one global function; a test replaces it to record
  violations and restores it at the end. This works only in a debug build (suggested).

## Design rules
- Use spdlog directly. Do not write an own logging facade.
- Loggers are by topic, sinks by destination. Other modules never know the destination.
- Sinks: browser console (web), error file next to the executable, detailed file,
  in-memory ring buffer (tests). Later: editor output widget, in-game console.
- Only this module creates loggers and sinks.
- Call trace, debug and info through macros with a compile-time level. Call warn, err and
  critical through a logger object.
- Do not create threads and do not use spdlog async mode. Use single-threaded sinks if
  the library offers them (verify).
- Level meanings:
  - trace: noisiest. Each loading step, per-frame events.
  - debug: developer diagnostics. State changes, parameter values.
  - info: normal important events. Startup, level loaded.
  - warn: unexpected, work continues. Optional asset missing, fallback used.
  - err: an operation failed, the program lives. File not loaded, shader failed.
  - critical: cannot continue. Out of memory, renderer failed. spdlog does not stop
    the program; the caller does.
  - off: not a message level. A threshold meaning "output nothing".
- Unverified: level names and single-threaded sinks come from memory. Source, pinned
  version, CMake target and emcc flags are unknown. A usage example is added when the
  library is added.

## Test strategy
To be written by the roadmap chat.

## Decisions
ADR-002, ADR-005
