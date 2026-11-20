# Modules

Hard limit: 1 line per module. Module list: one line each, no prose.
Details of a module live in docs/modules/<name>.md; this file only lists them.

Row format: docs/templates.md (module list row).
- status: planned | in progress | stable
- depends on: module names and libs separated by commas, or "none"
- keep the list sorted by dependency level: modules with no dependencies first
- a module is added here in the same Delta as its first docs/modules/<name>.md,
  or earlier, as "planned", when the architecture chat names it
- a module is renamed or removed only with a note in the Delta

| name | purpose | status | depends on |
|---|---|---|---|
| common | runtime handles, container aliases, expected alias | planned | none |
| clock | current time, with a fake clock for tests | planned | common |
| logging | loggers, sinks, contract check | planned | common, spdlog |
| resources | AssetId and asset references | planned | common, clock, logging |
| eventloop | main loop, timers, coroutines, io thread of the desktop | planned | common, clock, logging |
| memory | frame arena and per-type pools, lazy init (late, before the first game) | planned | to be set |
| tasks | task/job abstraction, single-threaded first (later) | planned | to be set |
| platform | window, input, lifecycle; one module, split inside by files | planned | eventloop, common |
