---
name: tweak
description: Apply iterative modifications or targeted refinements to files modified during the current session.
disable-model-invocation: true
metadata:
  opencode/autoinvoke: false
---

# Session Iterative Refinement Skill

## Procedure
1. **Scope Resolution:**
   - Identify all files created, edited, or modified within the current working session.
2. **Instruction Parsing:**
   - Parse the human feedback provided in the prompt.
3. **Targeted Editing:**
   - Apply the precise edits only to the relevant session files.
   - Maintain architectural consistency and adhere to existing guidelines (e.g., `docs/cpp_guidelines.md` for C++).
   - Avoid touching unrelated files or altering overall project structure unless instructed.

## Output Rules
- Output full modified blocks or clear diffs.
- Keep explanation to an absolute minimum.
