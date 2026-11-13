# Lib: spdlog
Rules for using the library, not why we chose it (see ADR-002).
**Source:** not added yet
**Pinned:** not pinned yet
**Status:** accepted        **Link:** ADR-002

## What we use it for
All logging. Only the module logging creates loggers and sinks.

## Levels
- trace: noisiest. Each loading step, per-frame events.
- debug: developer diagnostics. State changes, parameter values.
- info: normal important events. Startup, level loaded.
- warn: unexpected, work continues. Optional asset missing, fallback used.
- err: an operation failed, the program lives. File not loaded, shader failed.
- critical: cannot continue. Out of memory, renderer failed. spdlog does not
  stop the program; we do.
- off: not a message level. A threshold meaning "output nothing".
In release trace, debug and info are removed at compile time (ADR-002).

## Usage rules
- Do: log through our macros with a compile-time level.
- Do not: create loggers or sinks outside the module logging.
- Do not: create threads or use async mode (constraints.md). Use single-threaded
  sinks if the library offers them.

## Minimal example
To be written when the library is added.

## Known pitfalls
none known yet

## Build notes
unknown yet (CMake target, emcc flags)

## Verified
unverified: level names and the single-threaded sinks come from memory.
