---
name: revise
description: Apply requested changes to the files changed by the last /implement, even if the code is correct. Argument: the changes.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Arguments: the module name (first word), then the requested changes: $ARGUMENTS

Rules:
1. Read the pack /tmp/agent/pack-revise-<module>.md with ONE Read call; do not search the
   repository. If it is missing, stop and tell the human to run
   ./scripts/module-pack.mjs revise <module>.
   Change only files that the diff in the pack shows as changed. If you cannot identify
   the files, stop and report.
2. Make exactly the requested changes, nothing else. The code is already correct and passes
   its tests; do not "improve" anything that was not requested.
3. If a requested change needs a file outside that list, stop and report.
4. If a change makes a test fail, do not edit the test. Report the failing test.
5. Do not make design decisions. If a request is ambiguous, stop and report the options.

Do not build or run tests: the human does. Report as the Task report in docs/reports.md.
Under "Acceptance" list each requested change by number.
