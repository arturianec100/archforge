---
name: revise
description: Apply requested changes to the files changed by the last /implement, even if the code is correct. Argument: the changes.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Apply these changes: $ARGUMENTS

Rules:
1. Change only files edited by the last /implement. Take the list from its report ("Changed")
   in this conversation; if there is none, use the uncommitted changes from git status.
   If you cannot identify the files, stop and report.
2. Make exactly the requested changes, nothing else. The code is already correct and passes
   its tests; do not "improve" anything that was not requested.
3. If a requested change needs a file outside that list, stop and report.
4. If a change makes a test fail, do not edit the test. Report the failing test.
5. Do not make design decisions. If a request is ambiguous, stop and report the options.

Build and run tests. Report as the Task report in docs/reports.md.
Under "Acceptance" list each requested change by number.
