# AGENTS.md

C++20 3D game engine and games. Toolchain: gcc 14, clang 19, latest emcc. MSVC is ignored.

## Rules
1. Do not create threads (std::thread, std::async, pthread).
2. Do not add dependencies, submodules or CMake options unless the human asks.
3. Do not edit or delete existing tests to make them pass.
4. Do not guess library APIs. Read docs/libs/<name>.md; if it is missing, follow step 7.
5. Do only what was asked. If the request needs a design decision, stop and give options.
6. Do not run git commit or git push. The human commits.

## Before you write or edit code
Applies to every task that writes, edits or fixes C++ code or its tests. Do the steps in this
order. Do not skip a step, even if the task looks small.

1. Read docs/conventions.md.
2. Read docs/decisions.md completely. Entries with "Scope: global" apply to every task.
   Entries with "Scope: module <name>" apply when the task touches that module.
   A candidate in docs/open-questions.md is not a decision: do not assume it.
3. Find the target module. List the module docs (the module name is the file name without .md):

       find docs/modules -type f -name '*.md' ! -name '_template.md' ! -name 'README.md' | sort

   The target module is the one whose name the task text explicitly mentions. If the task
   mentions no module, skip steps 4-7: they are not for you. Work with steps 1-2 and the
   files the task itself names.
4. Read docs/modules/<target>.md.
5. Read docs/modules/README.md. Find the row of the target module and look at its
   "depends on" column. For each name in that column:
   - a module: read docs/modules/<name>.md;
   - a lib: read docs/libs/<name>.md.
   Only the names in that column. Do not follow the dependencies of the dependencies.
   Do not read the docs of any other module.
6. List the source files with these commands, and only with them (no ls, no glob, no grep).
   The lists are a hint: you decide which files of them are relevant to the task.

       find engine/<module> -type f \( -name '*.h' -o -name '*.hpp' -o -name '*.cpp' \) | sort
       find editor/<module> -type f \( -name '*.h' -o -name '*.hpp' -o -name '*.cpp' \) | sort

   Run both for the target module and for every module of step 5. A module lives in one of the
   two directories: the other command prints "No such file", which is normal.
   Then read the relevant files from the lists. Usually: headers of the target module and of
   its dependencies; the .cpp files only of the target module, and only if the task changes or
   fixes them. Tests are written from the module doc and the headers.
7. If a module doc named in steps 4-5 does not exist, stop and name its path. Do not guess its
   content and do not search for it.
   If a lib doc named in step 5 does not exist, stop and name its path, then ask the human
   whether to use the library from memory for this task. Ask only if you know the API the task
   needs; if you do not, say which API you lack and stop. Use memory only after an explicit yes
   for this task; a yes does not carry over to other tasks. Do not search. In Problems of the
   report write one line per library: "<name> used from memory, verify".

If the task came with a module pack (a file /tmp/agent/pack-*.md or text that starts with
one), steps 1-6 are already done inside it: do not read those files again and do not run find.
If something you need is not in the pack, stop and name the path (step 7).

## Commands
Setup (once):  `git submodule update --init --recursive`
Configure:  `cmake --preset test-native`        # only on first run or after CMake/submodule changes
Build:      `cmake --build --preset test-native`
Test:       `ctest --preset test-native`
Web build:  `cmake --preset test-emscripten && cmake --build --preset test-emscripten && ctest --preset test-emscripten`
Agents do not build or run tests: the human does. In a report write "not run" for Build and Tests.

## Reports
When a skill asks for a report, use the format in docs/reports.md.
