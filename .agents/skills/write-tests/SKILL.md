---
name: write-tests
description: Write tests for one module from its specification. Argument: module name, e.g. common.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Write tests for module $ARGUMENTS.

Rules:
1. Read the pack /tmp/agent/pack-write-tests-<module>.md with ONE Read call. It holds
   conventions, decisions, the module doc, its headers, and the docs and headers of its dependencies.
   Do not search the repository and do not open other files. If the pack is missing, stop
   and tell the human to run ./scripts/module-pack.mjs write-tests <module>.
2. Create or change only test files of this module (where tests live: docs/conventions.md, verify).
3. Stop and report, change nothing more, if: the module doc and the headers disagree, a needed file is missing,
   the work is ambiguous, or it needs a change outside the test files.
4. Derive tests only from the module's "Behavior rules" and "Test strategy" and the headers.
5. If a test fails, do not fix the implementation. Report the failing test and the rule ID it checks.

Do not build or run tests: the human does. Report as the Task report in docs/reports.md.
