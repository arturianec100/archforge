# Module: logging

Max 120 lines. Contract only. Implementation details are read from code.

## Requirements (from the human)
- Modules do not know where output goes: confirmed (ADR-002).
- spdlog is used directly, without an own facade. Version: tag v1.17.0, git submodule at
  thirdparty/spdlog, header-only, built with SPDLOG_NO_EXCEPTIONS: confirmed.
- Loggers by topic: main, resources, engine, game, network (network is not needed in the first game): confirmed.
- Sinks: browser console via emscripten_log (web), error file `error.log` in the current working
  directory (desktop), in-memory record buffer for tests: confirmed. A detailed file is not built now.
- Later: editor output widget and in-game console: confirmed (ADR-002).
- Compile-time level: `SPDLOG_ACTIVE_LEVEL` per build, for spdlog macros. At init, each logger's runtime
  level is set from the same value: confirmed.
- No single format for all sinks: each sink has its own pattern: confirmed.
- `check` (ADR-009) lives in this module: confirmed.
- With ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS defined, a failed `check` appends a stack trace from
  `diagnostics`: confirmed.
- err and critical records flush every sink at once: confirmed.

## Purpose
Create and configure all loggers and sinks. Other modules only use them. Owns the contract check
`check` (ADR-009). It does not decide what other modules log.

## Public API
- Logger accessors (free functions): `main_logger()`, `resources_logger()`, `engine_logger()`,
  `game_logger()`, `network_logger()`. Each returns `spdlog::logger&` (default names).
- Level macros: `ARF_LOG_TRACE`, `ARF_LOG_DEBUG`, `ARF_LOG_INFO`. They take a logger and a format.
  warn, err and critical are called on the logger object, without macros.
- Initialization: one function creates all loggers and sinks. Called once at program start.
- Sink aliases: one alias per sink kind, resolving to the thread-safe or single-thread spdlog type.
- `check`: contract check (ADR-009). Overloads: default logger, an explicit spdlog logger, a file descriptor.
- `ARF_CHECK(cond, fmt, args...)` and `ARF_CHECK_TO(target, cond, fmt, args...)`: add the condition text
  and `std::source_location::current()`. With `ARF_STRIP_MESSAGES` they pass empty text.
- A record buffer sink for tests: stores records of (level, topic, text).

## Threading model
Desktop has an io thread (eventloop), so desktop loggers and sinks are thread-safe. Wasm is
single-threaded (docs/constraints.md), so its sinks have no locks. No spdlog async mode.

## Behavior rules
- B1: With `SPDLOG_ACTIVE_LEVEL` above trace/debug/info, the `ARF_LOG_*` macros compile to nothing
  and their arguments are not evaluated (verify with the pinned spdlog).
- B2: warn, err and critical are called on the logger object, so `SPDLOG_ACTIVE_LEVEL` does not remove them.
- B3: removed (detailed default logger is deferred).
- B4: Before initialization, every topic logger writes to stderr at error level only (default).
- B5: Each accessor returns the same logger object for the whole process lifetime.
- B6: Logger and sink aliases resolve to thread-safe types when `ARF_LOG_MT` is defined
  (default: on on desktop, off on wasm).
- B7: Initialization sets each logger's runtime level from `SPDLOG_ACTIVE_LEVEL` (suggested).
- B8: A failed `check` returns false in every build and never traps (ADR-009). It logs at error level
  to the chosen target.
- B9: With ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS defined, a failed `check` appends
  `diagnostics::format(diagnostics::capture())` to its message. Default: defined in debug builds only.
- B10: With `ARF_STRIP_MESSAGES`, `ARF_CHECK` and `ARF_CHECK_TO` pass empty strings and no stack trace
  is printed (ADR-009). The call still returns false.
- B11: The file-descriptor overload writes the same text as the logger overload, with `write(2)` in
  a loop for partial writes. Write errors are ignored (default).
- B12: The desktop error file receives err and critical records from every topic logger (default).
- B13: Every err and critical record flushes all sinks before the call returns (default).
- B14: spdlog does not throw (SPDLOG_NO_EXCEPTIONS). How spdlog reports its own errors: verify.

## Design rules
- Use spdlog directly. No own facade. Link it header-only from the submodule.
- Loggers are by topic, sinks by destination. Other modules never know the destination.
- Sinks are not built outside this module.
- Wasm console sink: emscripten_log. Level mapping (default, verify flags):
  trace, debug, info -> EM_LOG_INFO; warn -> EM_LOG_WARN; err, critical -> EM_LOG_ERROR.
- Desktop console: stderr via spdlog (default).
- The error file is `error.log` in the current working directory.
- Each sink has its own pattern. There is no shared format.
- Record buffer keeps (level, topic, text). The `where` location is part of the text, not a field.
- `check` formats its message only when the condition is false (`std::format_string` and a pack of arguments).
- The fd overload formats with `std::format` into a string first, then writes it with `write(2)`.
- Level meanings:
  - trace: noisiest. Each loading step, per-frame events.
  - debug: developer diagnostics. State changes, parameter values.
  - info: normal important events. Startup, level loaded.
  - warn: unexpected, work continues. Optional asset missing, fallback used.
  - err: an operation failed, the program lives. File not loaded, shader failed.
  - critical: cannot continue. Renderer failed. The logger does not stop the program; the caller decides.
- The module includes `diagnostics` only under ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS. The CMake link
  dependency is always present (modules/README.md).

## Test strategy
Tests use doctest (ADR-010, to be written). No test of this module checks a trap or a process exit.
- Record buffer: a `check` with a true condition writes nothing; with a false condition it writes one error
  record that contains the message and the expression text (B8).
- With `ARF_STRIP_MESSAGES`, the record text is empty and the return value is still false (B10).
- Level: a trace record is absent when `SPDLOG_ACTIVE_LEVEL` is above trace (B1).
- Fd overload: write into a pipe and read it back (B11).

## Decisions
ADR-002 (logging), ADR-009 (check). Open: none for this module.