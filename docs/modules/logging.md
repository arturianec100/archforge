# Module: logging

Max 150 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Modules do not know where output goes: confirmed.
- spdlog is used directly, without an own facade. Version: tag v1.17.0, git submodule at
  thirdparty/spdlog, header-only, built with SPDLOG_NO_EXCEPTIONS: confirmed.
- Loggers by topic: main, resources, engine, game, network (network is not needed in the first game): confirmed.
- Sinks: browser console via emscripten_log (web), error file `error.log` in the current working
  directory (desktop), in-memory record buffer for tests: confirmed. The detailed default logger (B3)
  writes to stdout on desktop and to emscripten_log on wasm: confirmed.
- Later: editor output widget and in-game console: confirmed.
- Compile-time level: `SPDLOG_ACTIVE_LEVEL` per build, applied to spdlog's own macros
  (SPDLOG_LOGGER_TRACE, _DEBUG, _INFO). No module defines its own level macros: confirmed.
  At init, each logger's runtime level is set from the same value: confirmed.
- No single format for all sinks: each sink has its own pattern: confirmed.
- `check` (ADR-009) lives in this module: confirmed.
- With ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS defined, a failed `check` appends a stack trace from
  `diagnostics`: confirmed.
- err and critical records flush every sink at once: confirmed.
- Initialization takes one struct, `InitSettings`, with one field: the error file path. Empty means no file; ignored on wasm: confirmed.
- All sinks are single-thread: no locks, no `ARF_LOG_MT`: confirmed.
- Log calls come from the main thread only; the desktop io thread does not log (default; a change is made in this doc).

## Purpose
Create and configure all loggers and sinks. Other modules only use them. Owns the contract check
`ARF_CHECK` (ADR-009). It does not decide what other modules log.

## Public API
All names are in `arf::logging` (ADR-006).
- Logger accessors (free functions): `main()`, `resources()`, `engine()`,
  `game()`, `network()`. Each returns `spdlog::logger&` (default names).
- `detailed()` (suggested name): the detailed default logger of B3, returns `spdlog::logger&`.
- Logging calls: spdlog's own macros `SPDLOG_LOGGER_TRACE`, `SPDLOG_LOGGER_DEBUG`, `SPDLOG_LOGGER_INFO`
  with a logger argument. warn, err and critical are called on the logger object.
- `init(InitSettings)`: creates all loggers and sinks. Called once at program start.
- `InitSettings`: one field, the error file path. Empty means no file. Ignored on wasm.
- Sinks are single-thread spdlog types; there is no thread-safe switch.
- `ARF_CHECK(cond, fmt, args...)` and `ARF_CHECK_TO(target, cond, fmt, args...)`: the only public
  contract check (ADR-009). Both are declared in `logging.h`. Each is a macro that captures the condition text and
  `std::source_location::current()` and calls the internal `detail::check_impl`. With
  `ARF_STRIP_MESSAGES` they pass empty text. Target: the default logger `main()` for `ARF_CHECK`;
  any spdlog logger or a file descriptor for `ARF_CHECK_TO`.
- Internal, not for callers (namespace `arf::logging::detail`): `check_impl` (template, formats the
  message only on failure, B8) and `check_failed` (overloads for logger and fd, defined in check.cpp).
  The public surface is macros only: the call-site location and the argument pack need a template,
  and a template is not a stable public function here.
- `RecordBuffer`: collects `Record` (level, topic, text) from test sinks. `set_test_sink(RecordBuffer*)`
  connects one test sink to each topic logger; `nullptr` restores the default sinks. The sink sets the topic.

## Consumer summary
For agents of other modules that log or check contracts. Facts only; the rules below state them.
- Get a logger with the topic accessor (`main()`, `engine()`, ...). The same object is returned for the
  whole process lifetime (B5).
- Use the SPDLOG_LOGGER_TRACE, _DEBUG and _INFO macros with a logger argument. In a build with a higher
  `SPDLOG_ACTIVE_LEVEL` they compile to nothing and their arguments are not evaluated (B1).
  warn, err and critical are called on the logger object and stay in every build (B2).
- `ARF_CHECK(cond, fmt, ...)` and `ARF_CHECK_TO(...)` are declared in `logging.h`; include that header to use them.
  They are for a broken caller contract. They log at error level and return false in
  every build; they never trap. Return a safe value when it is false (B8, ADR-009).
- A failed check can append a stack trace (B9). Messages are stripped in release wasm; the return value stays (B10).
- Tests may connect a `RecordBuffer` sink (`set_test_sink`); it is for tests only (Public API).
- Threading: call logging from the main thread only (Threading model).

## Threading model
All sinks are single-thread: no locks, no spdlog thread-safe types. Log calls come from the main thread
only (default). Wasm is single-threaded (docs/constraints.md). The desktop io thread (eventloop) does not
log (default; a change is made in this doc). No spdlog async mode.

## Behavior rules
- B1: With `SPDLOG_ACTIVE_LEVEL` above trace/debug/info, the SPDLOG_LOGGER_TRACE, _DEBUG and _INFO
  macros compile to nothing and their arguments are not evaluated (verify with the pinned spdlog).
- B2: warn, err and critical are called on the logger object, so `SPDLOG_ACTIVE_LEVEL` does not remove them.
- B3: A detailed default logger exists in every build. It receives every record that the macros of B1 keep:
  in release that is warn and above. It writes to stdout on desktop and to emscripten_log on wasm (confirmed).
- B4: Before initialization, every topic logger writes to stderr at error level only (default).
- B5: Each accessor returns the same logger object for the whole process lifetime.
- B6: removed (`ARF_LOG_MT` dropped; sinks are single-thread, see Threading model).
- B7: Initialization sets each logger's runtime level from `SPDLOG_ACTIVE_LEVEL` (suggested).
- B8: A failed `ARF_CHECK` returns false in every build and never traps (ADR-009). It logs at error level
  to the chosen target.
- B9: With ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS defined, a failed `ARF_CHECK` appends
  `diagnostics::stacktrace()` to its message. Default: defined in debug builds only.
- B10: With `ARF_STRIP_MESSAGES`, `ARF_CHECK` and `ARF_CHECK_TO` pass empty strings and no stack trace
  is printed (ADR-009). The call still returns false.
- B11: The file-descriptor overload writes the same text as the logger overload, with `write(2)` in
  a loop for partial writes. Write errors are ignored (default).
- B12: The desktop error file receives err and critical records from every topic logger (default).
- B13: Every err and critical record flushes all sinks before the call returns (default).
- B14: spdlog does not throw (SPDLOG_NO_EXCEPTIONS). How spdlog reports its own errors: verify.
- B15: `init` called a second time is a violation of the caller: `ARF_CHECK` logs and returns false, and the first setup stays.

## Design rules
- Use spdlog directly. No own facade. Link it header-only from the submodule.
- Loggers are by topic, sinks by destination. Other modules never know the destination.
- Sinks are not built outside this module.
- Wasm console sink: emscripten_log. Level mapping (default, verify flags):
  trace, debug, info -> EM_LOG_INFO; warn -> EM_LOG_WARN; err, critical -> EM_LOG_ERROR.
- Desktop console: stderr via spdlog (default).
- Detailed default logger (B3): stdout via spdlog on desktop, the same emscripten_log sink on wasm (default).
- The error file is `error.log` in the current working directory.
- Each sink has its own pattern. There is no shared format.
- `RecordBuffer` stores `Record` values (level, topic, text) in a `std::vector<Record>`. The `where` location is part of the text, not a field. The test sink sets `topic` when it is connected to a logger.
- `check_impl` formats its message only when the condition is false (`std::format_string` and a pack of arguments).
- The fd overload of `check_failed` formats with `std::format` into a string first, then writes it with `write(2)`.
- `SPDLOG_ACTIVE_LEVEL` must be defined the same way for every target that includes spdlog, otherwise
  the same call compiles differently in different modules (default: set in the top-level CMake).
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
Tests use doctest (ADR-010). No test of this module checks a trap or a process exit.
- Record buffer: an `ARF_CHECK` with a true condition writes nothing; with a false condition it writes one error
  record that contains the message and the expression text (B8).
- With `ARF_STRIP_MESSAGES`, the record text is empty and the return value is still false (B10).
- Level: a SPDLOG_LOGGER_TRACE record is absent when `SPDLOG_ACTIVE_LEVEL` is above trace (B1).
- Detailed logger (B3): it exists after `init`; test its level and sink type, not its output text.
- Fd overload: write into a pipe and read it back (B11).
- Each test that calls `set_test_sink` restores the default with `nullptr` at its end (ADR-007).

## Decisions
Global ADR-006, ADR-007, ADR-009, ADR-010. No module-specific ADRs.
