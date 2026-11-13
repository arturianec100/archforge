# Modules

Hard limit: 1 line per module. Module list: one line each, no prose.
Details of a module live in docs/modules/<name>.md; this file only lists them.

Line format: `name | purpose (one short phrase) | status | depends on`
- status: planned | in progress | stable
- depends on: module names and libs separated by commas, or "none"
- keep the list sorted by dependency level: modules with no dependencies first
- a module is added here in the same Delta as its first docs/modules/<name>.md,
  or earlier, as "planned", when the architecture chat names it
- a module is renamed or removed only with a note in the Delta

| name | purpose | status | depends on |
|---|---|---|---|
| common | basic types, ids, containers aliases | planned | none |
| logging | creates all loggers and sinks | planned | common, spdlog |
