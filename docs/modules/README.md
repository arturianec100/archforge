# Modules

Hard limit: 1 line per module. Module list: one line each, no prose.
Details of a module live in docs/modules/<name>.md; this file only lists them.

Row format: docs/templates.md (module list row).
- depends on: the only place of dependencies; module docs do not list them. Module names and lib names (docs/libs/<name>.md, the doc may not exist yet) separated by commas, or "none". Scripts read this column; "used by" is computed
- keep the list sorted by dependency level: modules with no dependencies first
- a module is added here in the same Delta as its first docs/modules/<name>.md,
  or earlier, when the architecture chat names it
- a module is renamed or removed only with a note in the Delta
- implementation status of modules: docs/roadmap/_INDEX.md

| name | purpose | depends on |
|---|---|---|
| diagnostics | stack trace as text: `stacktrace()` (boost, emscripten, noop backends) | boost-stacktrace (system) |
| common | runtime handles, container and fixed-width integer aliases, expected alias, failEmptyCall | boost-container, boost-unordered, boost-circular_buffer, entt, tl-expected, diagnostics |
| clock | duration, monotonic_now() and time_now(), pause mask and clocks | common |
| jsbridge | JS text (EM_ASM, EM_JS) in one place; empty for now | none |
| logging | loggers, sinks, contract check `check` (ADR-009) | common, spdlog, diagnostics |
| resources | AssetId and asset references | common, clock, logging |
| eventloop | main loop, frame and fixed schedules, timers, turn hooks, coroutines, io thread of the desktop | common, clock, logging |
| scene | transforms, render interpolation (previous and current state, teleport); contract not written yet | eventloop, common |
| memory | frame arena and per-type pools, lazy init (late, before the first game) | to be set |
| tasks | task/job abstraction, single-threaded first (later) | to be set |
| platform | window, lifecycle, platform event queue (open kinds); graphics context is the renderer's | common, eventloop, SDL3 (desktop), emscripten C API (web) |
| input | keys, mouse, touch, gamepads, sensors, action mapping; contract not written yet (Q-013) | platform, eventloop, SDL3 |
| browser_games_portal | adapter over one browser games portal SDK, ads and portal pause; compiled only into portal builds | platform, jsbridge, eventloop |

