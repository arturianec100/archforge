# AGENTS.md

C++20 3D game engine and games. Toolchain: gcc 14, clang 19, latest emcc. MSVC is ignored.

## Rules
1. Do not create threads (std::thread, std::async, pthread).
2. Do not add dependencies, submodules or CMake options unless the human asks.
3. Do not edit or delete existing tests to make them pass.
4. Do not guess library APIs. Read docs/libs/<name>.md or stop and ask.
5. Do only what was asked. If the request needs a design decision, stop and give options.
6. Do not run git commit or git push. The human commits.

## Code
Before writing code read docs/conventions.md.

## Decisions
Never read docs/decisions.md. Accepted decisions are in docs/decisions-digest.md: read it if your
task's Read field lists it. A candidate in docs/open-questions.md is not a decision: do not assume it.

## Commands
Setup (once):  git submodule update --init --recursive
Configure:  cmake --preset test-native        # only on first run or after CMake/submodule changes
Build:      cmake --build --preset test-native
Test:       ctest --preset test-native
Web build:  cmake --preset test-emscripten && cmake --build --preset test-emscripten && ctest --preset test-emscripten
Agents do not build or run tests: the human does. In a report write "not run" for Build and Tests.

## Reports
When a skill asks for a report, use the format in docs/reports.md.
