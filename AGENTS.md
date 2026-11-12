# AGENTS.md

C++20 3D game engine and games. Toolchain: gcc 14, clang 19, latest emcc. MSVC is ignored.
Docs map: docs/README.md. Limits and budgets: docs/constraints.md.

## Rules
1. Do not create threads (std::thread, std::async, pthread). See docs/constraints.md.
2. Do not add dependencies, submodules or CMake options unless the human asks.
3. Do not edit or delete existing tests to make them pass.
4. Do not guess library APIs. Read docs/libs/<name>.md or stop and ask.
5. Do only what was asked. If the request needs a design decision, stop and give options.
6. Do not run git commit or git push. The human commits.

## Code
Before writing code read docs/conventions.md.

## Commands
Configure:  <fill>
Build:      <fill>
Test:       <fill>
Web build:  <fill>
After any code change: build and run tests. Report real results, never guess them.

## Reports
When a skill asks for a report, use the format in docs/reports.md.
