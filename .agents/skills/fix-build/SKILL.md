---
name: fix-build
description: Fix a build or toolchain problem. Argument: short problem description or log excerpt.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---
Fix this build problem: $ARGUMENTS

Read docs/constraints.md. The problem is in the argument (a description or a log excerpt).
Do not build or run tests to reproduce it: the human does.
Change only build files: CMakeLists.txt, *.cmake, CMake presets, build scripts.
Never edit .cpp or .h files. If the fix needs a source change, stop and report it.
Keep incremental builds fast (Ninja, ccache, mold/lld). Do not add dependencies.
Report as the Task report in docs/reports.md.
