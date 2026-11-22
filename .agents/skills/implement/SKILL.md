---
name: implement
description: Implement one module from its doc and headers. Argument: module name, e.g. common.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Implement module $ARGUMENTS.

Rules:
1. Read the pack /tmp/agent/pack-implement-<module>.md with ONE Read call. It holds
   conventions, decisions, the module doc, its headers and sources, and the docs and headers of its dependencies.
   Do not search the repository and do not open other files. If the pack is missing, stop
   and tell the human to run ./scripts/module-pack.mjs implement <module>.
2. Change only the source files of this module. Do not change public headers or docs.
3. Stop and report, change nothing more, if: the module doc and the headers disagree, a needed file is missing,
   the work is ambiguous, or it needs a change outside the module's sources.
4. Do not make design decisions. If the work needs one, stop and report the options.

Make the Behavior rules of the module doc true. Do not build or run tests: the human does.
Report as the Task report in docs/reports.md.
