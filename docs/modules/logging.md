# Module: logging

Contract only. Max 120 lines. Headers and .cpp files are written from this doc.

## Requirements (from the human)
- Modules do not know where output goes. spdlog is used directly, with no facade: tag v1.17.0, thirdparty/spdlog, header-only, SPDLOG_NO_EXCEPTIONS. (confirmed)
- Loggers by topic: main, resources, engine, game, network (network is not needed in the first game). (confirmed)
- Sinks: emscripten_log (web), error file `error.log` in the current working directory (desktop), in-memory RecordBuffer for tests. The detailed default logger (B3) writes to stdout on desktop and to emscripten_log on wasm. Editor widget and in-game console come later. (confirmed)
- Compile-time level: CMake option ARF_LOG_ACTIVE_LEVEL, set on archforge_engine as SPDLOG_ACTIVE_LEVEL. No module defines its own level macros. At init, runtime levels are set from the same value. (confirmed)
- Each sink has its own pattern. (confirmed)
- `check` (ADR-009) and check groups (ADR-022) live in this module, declared in check.h. (confirmed)
- With ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS defined, a failed check appends a stack trace from `diagnostics`. (confirmed)
- err and critical records flush every sink. Sinks are single-thread, no locks, no ARF_LOG_MT. Log calls come from the main thread only (default). (confirmed)
- `init` takes one struct, InitSettings, with one field: the error file path. Empty means no file; ignored on wasm. (confirmed)

## Purpose
Create and configure all loggers and sinks. Other modules only use them. Owns the contract checks (ADR-009, ADR-022). It does not decide what other modules log.

## Public API
All names are in `arf::logging` (ADR-006).
- logging.h: topic accessors (free functions) `main()`, `resources()`, `engine()`, `game()`, `network()`, each returning `spdlog::logger&`. `detailed()` returns the detailed default logger (B3). `init(InitSettings)` creates all loggers and sinks, once, at program start. `RecordBuffer` collects `Record` (level, topic, text) from test sinks; `set_test_sink(RecordBuffer*)` connects one buffer to each topic logger, and `nullptr` restores the default sinks.
- logging.h: logging is spdlog's macros `SPDLOG_LOGGER_TRACE`, `SPDLOG_LOGGER_DEBUG`, `SPDLOG_LOGGER_INFO` with a logger argument. warn, err and critical are called on the logger object.
- check.h: contract checks, four macros. Each captures the condition text and `std::source_location::current()`, then calls `detail::check_impl`.
  - `ARF_CHECK_IN_TO(target, group, cond, fmt, args...)`: the full form.
  - `ARF_CHECK_TO(target, cond, fmt, args...)`: group ALWAYS.
  - `ARF_CHECK_IN(group, cond, fmt, args...)`: target `main()`.
  - `ARF_CHECK(cond, fmt, args...)`: group ALWAYS, target `main()`.
  - `target` is any spdlog logger or a file descriptor. `ARF_CHECK_ALWAYS` is 1, defined in check.h; the name ALWAYS is reserved.
- check.h, internal (namespace `arf::logging::detail`): `check_impl` (template, formats only on failure, B8) and `check_failed` (overloads for logger and fd, in check.cpp).

## Consumer summary
- Get a logger with a topic accessor from logging.h. The same object is returned for the whole process lifetime (B5).
- Use SPDLOG_LOGGER_TRACE, _DEBUG and _INFO with a logger argument. With a higher SPDLOG_ACTIVE_LEVEL they compile to nothing and their arguments are not evaluated (B1). warn, err and critical stay in every build (B2).
- Contract checks are four macros from `check.h`. A failed check logs at error level and yields false (B8). A check whose group is off yields true and does not evaluate its condition (B20). ARF_CHECK and ARF_CHECK_TO are always on (B21).
- Pass the invariant as the condition of a check, never a literal. The log shows the condition text as written (B23).
- When a check yields false, return a safe value (ADR-009).
- Call logging and checks from the main thread only (Threading model).
- Only tests connect a RecordBuffer.

## Threading model
All sinks are single-thread: no locks, no spdlog thread-safe types, no async mode. Log calls and checks come from the main thread only (default). Wasm is single-threaded (constraints.md). The desktop io thread does not log (default).

## Behavior rules
- B1: With `SPDLOG_ACTIVE_LEVEL` above trace, debug or info, the matching SPDLOG_LOGGER macros compile to nothing and their arguments are not evaluated (verify with the pinned spdlog).
- B2: warn, err and critical are called on the logger object, so `SPDLOG_ACTIVE_LEVEL` does not remove them.
- B3: A detailed default logger exists in every build. It receives every record that B1 keeps: in release, warn and above. It writes to stdout on desktop and to emscripten_log on wasm (default).
- B4: Before initialization, every topic logger writes to stderr at error level only (default).
- B5: Each accessor returns the same logger object for the whole process lifetime.
- B6: removed.
- B7: Initialization sets each logger's runtime level from `SPDLOG_ACTIVE_LEVEL` (suggested).
- B8: A failed check of any of the four macros returns false in every build and never traps (ADR-009). It logs at error level to its target.
- B9: With ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS defined, a failed check appends `diagnostics::stacktrace()` to its message. The CMake option is off by default and on in debug presets.
- B10: With `ARF_STRIP_MESSAGES`, every check macro passes empty text and prints no stack trace (ADR-009). The call still returns false.
- B11: The file-descriptor overload writes the same text as the logger overload, with `write(2)` in a loop for partial writes. Write errors are ignored (default).
- B12: The desktop error file receives err and critical records from every topic logger (default).
- B13: Every err and critical record flushes all sinks before the call returns (default).
- B14: spdlog does not throw (SPDLOG_NO_EXCEPTIONS). How spdlog reports its own errors: verify.
- B15: `init` called a second time is a violation of the caller: a check logs and yields false, and the first setup stays.
- B16: removed (was: IN macros evaluate their condition only when a group is 1; replaced by B20).
- B17: removed (levels removed, ADR-022).
- B18: removed (levels removed, ADR-022).
- B19: removed (replaced by B21).
- B20: A check whose group define is 1 evaluates its condition and reports a failure as B8. When the define is 0, the macro yields true, does not evaluate its condition or its target, and logs nothing.
- B21: ARF_CHECK and ARF_CHECK_TO use group ALWAYS, which is always 1. It cannot be turned off.
- B22: A group name that is not declared is a compile error (`ARF_CHECK_<name>` is not defined).
- B23: A check logs the text of its condition exactly as written at the call site, next to its message. A literal condition logs the literal (conventions, Using check).

## Design rules
- Use spdlog directly. Link it header-only from thirdparty/spdlog.
- Loggers are by topic, sinks by destination. Sinks are created only in this module.
- Wasm console sink: emscripten_log. Level mapping (default, verify): trace, debug, info -> EM_LOG_INFO; warn -> EM_LOG_WARN; err, critical -> EM_LOG_ERROR.
- Desktop console: stderr via spdlog (default). The error file is `error.log` in the current working directory.
- Each sink has its own pattern. There is no shared format.
- RecordBuffer stores `Record` values in a `std::vector`. The location is part of the text, not a field. The test sink sets `topic` when connected to a logger.
- check.h includes logging.h (for the logger type). logging.h does not include check.h.
- The check macros and functions are declared only in check.h. logging.h declares no check macro.
- `check_impl` formats its message only when the condition is false (`std::format_string` and a pack of arguments).
- The fd overload of `check_failed` formats with `std::format` into a string, then writes it with `write(2)`.
- `SPDLOG_ACTIVE_LEVEL` is set on archforge_engine from ARF_LOG_ACTIVE_LEVEL, for every target that includes spdlog.
- Group names are chosen by the module that uses them. Each group is declared in CMake with `arf_check_group(name)` and has one define `ARF_CHECK_<name>`, set to 1 or 0 by the build (ADR-022). logging declares only ALWAYS.
- Level meanings: trace = each loading step, per-frame events; debug = state changes, parameter values; info = startup, level loaded; warn = unexpected, work continues; err = an operation failed, the program lives; critical = cannot continue. The logger does not stop the program; the caller decides.
- The module includes `diagnostics` only under ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS. The CMake link dependency is always present (modules/README.md).

## Test strategy
Tests use doctest (ADR-010), in one file tests/logging_test.cpp (conventions, Files). No test of this module checks a trap or a process exit.
- Record buffer: a check with a true condition writes nothing; with a false condition it writes one error record that contains the message and the expression text (B8, B23).
- With `ARF_STRIP_MESSAGES` (a separate build), the record text is empty and the return value is still false (B10).
- Level: a SPDLOG_LOGGER_TRACE record is absent when `SPDLOG_ACTIVE_LEVEL` is above trace (B1).
- Group checks (B20, B22) need a build with the matching define set to 0 or 1, because they are compile-time. A build with group 0 must show that the condition is not evaluated.
- Detailed logger (B3): it exists after `init`; test its level and sink type, not its output text.
- Fd overload: write into a pipe and read it back (B11).
- Each test that calls `set_test_sink` restores the default with `nullptr` at its end (ADR-007).

## Decisions
Global: ADR-006, ADR-007, ADR-009, ADR-010, ADR-022. No module-specific ADRs.
