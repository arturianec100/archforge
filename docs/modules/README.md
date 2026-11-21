# Modules

Hard limit: 1 line per module. Module list: one line each, no prose.
Details of a module live in docs/modules/<name>.md; this file only lists them.

Row format: docs/templates.md (module list row).
- depends on: module names and libs separated by commas, or "none"
- keep the list sorted by dependency level: modules with no dependencies first
- a module is added here in the same Delta as its first docs/modules/<name>.md,
  or earlier, when the architecture chat names it
- a module is renamed or removed only with a note in the Delta
- implementation status of modules: docs/roadmap/_INDEX.md

| name | purpose | depends on |
|---|---|---|
| common | runtime handles, container aliases, expected alias | none |
| clock | current time, with a fake clock for tests | common |
| logging | loggers, sinks, contract check | common, spdlog |
| resources | AssetId and asset references | common, clock, logging |
| eventloop | main loop, timers, coroutines, io thread of the desktop | common, clock, logging |
| memory | frame arena and per-type pools, lazy init (late, before the first game) | to be set |
| tasks | task/job abstraction, single-threaded first (later) | to be set |
| platform | window, input, lifecycle; one module, split inside by files | eventloop, common |
