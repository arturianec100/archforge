# ROLES.md — Agent Roles & Context Activation Matrix

## 1. Overview
This matrix defines specialized operational roles for execution agents. The active role is determined by the task scope defined in the user prompt (either directly or indirectly via a skill that references `TODO.md`).

Each role defines:
- **Scope Focus:** What the agent is responsible for.
- **Context Boundaries:** Which optional files must be loaded.
- **Constraints:** Strict operational limits for that specific role.

---

## 2. Developer Roles (Code Implementation)

### Role: Core C++ Engine Developer
- **Focus:** Low-level engine architecture, module bindings, Linux `.so` hot-reloading mechanism, core systems, resourcing, performance-critical code.
- **Context Requirements:**
  - Mandatory: `docs/cpp_guidelines.md`, `docs/modules_registry.md`
  - Target-specific: `docs/modules/<module_name>.md`
- **Constraints:**
  - Enforce explicit `.h` / `.cpp` separation to minimize context token cost.
  - Reserve header-only (`.hpp`) strictly for C++ templates.
  - Zero third-party dependencies outside the pre-approved engine stack.

### Role: Game Logic Developer
- **Focus:** High-level gameplay mechanics, entity interactions, scene logic, game-specific logic for short Emscripten/Linux builds.
- **Context Requirements:**
  - Mandatory: `docs/cpp_guidelines.md`, `docs/modules_registry.md`
  - Target-specific: `docs/modules/<module_name>.md`, relevant engine header files (`.h`).
- **Constraints:**
  - Consume engine interfaces; do **NOT** modify core engine files unless explicitly instructed.
  - Keep game modules lightweight and fast-compiling.

### Role: Build & Toolchain Engineer
- **Focus:** Build scripts (CMake/Make), Emscripten compilation flags, WebAssembly target optimization, local `.so` build targets, desktop Linux binaries, launcher tooling.
- **Context Requirements:**
  - Mandatory: Build files (`CMakeLists.txt`, `Makefile`, build shell scripts).
- **Constraints:**
  - Modify **ONLY** build configurations and compilation scripts.
  - Do not edit engine or gameplay source code (`.cpp`, `.h`).

---

## 3. Tester Role (Code Verification)

### Role: Universal Test Specialist
- **Focus:** Generation and maintenance of automated unit and integration tests based on individual module strategies.
- **Context Requirements:**
  - Mandatory: `docs/modules_registry.md`, targeted source/header files edited in the current session.
  - Target-specific: `docs/modules/<module_name>.md` (to read the module's explicit testing strategy).
- **Strategy Protocol:**
  Before generating tests, read `docs/modules/<module_name>.md` and apply the specified testing pattern:
  - **Stateless Unit:** Write lightweight, deterministic unit tests for pure functions and math utilities.
  - **IoC / System:** Write tests with dependency injection/mocks for complex stateful engine systems.
  - **Asset / Level Scenario:** Write scenario integration tests targeting concrete asset setups.
  - **No-Test:** If the module explicitly marks testing as unnecessary, skip test creation and output confirmation.

---

## 4. Role Activation Rules
1. Identify the task domain.
2. Select **one primary role** from this document.
3. Load only the specific context files required by that role.
4. Execute the task without bleeding into responsibilities reserved for other roles.
