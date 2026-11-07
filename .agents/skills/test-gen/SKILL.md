---
name: test-gen
description: Generate automated tests for code modified during the current session, adhering to module-specific testing strategies.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---

# Test Generation Skill

## Procedure
1. **Target Identification:**
   - List all code files created or modified during the current session.
2. **Strategy Retrieval:**
   - Read `docs/modules_registry.md` to identify the relevant module(s).
   - Read the corresponding `docs/modules/<module_name>.md` to pull the explicit **testing strategy**:
     - *Stateless Unit:* Pure functions / deterministic math tests.
     - *IoC / System:* Dependency injection, mocks, stateful integration tests.
     - *Asset / Level Scenario:* Concrete asset compositions and level setups.
     - *No-Test:* If marked as unnecessary, skip test creation and output confirmation.
3. **Role Switch:**
   - Switch to the **Universal Test Specialist** role (`ROLES.md`).
4. **Generation:**
   - Write tests matching the identified module strategy.

## Output Rules
- Output fully functional test files without pseudo-code placeholders.
