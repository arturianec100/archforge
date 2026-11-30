# AGENTS.md

C++20 3D game engine and games. Toolchain: gcc 14, clang 19, latest emcc. MSVC is ignored.

## Rules
1. Do not create threads (std::thread, std::async, pthread).
2. Do not add dependencies, submodules or CMake options unless the human asks.
3. Do not edit or delete existing tests to make them pass.
4. Use only libraries listed in docs/libs/README.md (step 5) or named by the human (step 8). Do not guess library APIs.
5. Do only what was asked. If the request needs a design decision, stop and give options.
6. Agents may run `git commit` and `git push` on all branches except `main` (never commit to or push `main`).
7. For a task that edits C++ code (or its tests): do not read or edit CMake files, and do not read or edit anything under `thirdparty/` (any depth). Exception: if the task is about CMake, read and edit only CMake files, nothing else.

## Before you write or edit code
Applies to every task that writes, edits or fixes C++ code or its tests. Do the steps in this
order. Do not skip a step, even if the task looks small.

Files you already read in this session (conventions, decisions, module and lib docs, headers) are not read again unless the human asks for it.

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
   Read docs/libs/README.md. Also read docs/libs/<name>.md of every library listed there that
   serves the target module, even if it is not in the column.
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
8. If the task needs a library that is neither in docs/libs/README.md nor in the "depends on"
   column, and you know its API well enough for this task, write in Problems of the report:
   "<lib> used from memory, verify", and continue. If you do not know it well enough, stop, name
   the library and the knowledge you lack, and wait. You may propose a library with a reason in
   Questions of the report; it is not added. Only the human adds a library to docs/libs/README.md
   or allows it for one task. Do not search.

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
