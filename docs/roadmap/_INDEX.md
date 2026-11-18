# Roadmap index

Max 60 lines. Status of the phases of docs/roadmap/_GLOBAL_ROADMAP.md and the order of detailing.
The global roadmap owns the phase text and the dependencies (its section 4); this file owns
status only. Phase names are copied here for reading; if they differ, the global roadmap wins.
Who updates what: docs/lifecycle.md, sections 1, 2 and 4.

**Last stage ID used:** none  
The next stage gets the next number (S1, S2, ...). IDs are never reused, also after a stage file is deleted.

**Status:** not started | planned (stage file exists, phase not finished) | done.
**Note:** what is already done in a planned phase, or what is left.

| Phase | Name | Status | Stages | Note |
|---|---|---|---|---|
| P0 | Foundation & Harness | done | S1 | Size checks, formatting, sanitizers. S1 done: local CI builds and tests headlessly for Linux and Emscripten; format and ASan/UBSan presets work |
| P1 | Core Runtime & Platform | not started | - | |
| P2 | Reflection, Serialization & VFS | not started | - | |
| P3 | Rendering Foundation | not started | - | |
| P4 | Asset Pipeline (Cooker) | not started | - | |
| P5 | Scene & ECS Layer | not started | - | |
| P6 | Physics (Jolt) | not started | - | |
| P7 | Animation & Audio | not started | - | |
| P8 | Stylized Rendering Features | not started | - | |
| P9 | UI Framework (RmlUI + React-like) | not started | - | |
| P10 | Editor | not started | - | |
| P11 | Gameplay Micro-Framework | not started | - | |
| P12 | Web Release Readiness | not started | - | |
| P13 | Game 1 Vertical Slice → Ship | not started | - | |

## Candidates
**Ordered:** what to detail next. /plan-stage without an argument takes the first line.
The human edits this list ("next B, not A"). /plan-stage adds the rest of a scope that did not fit.
**Line format:** `P<N> [part of the phase] | why now | blocked by: ADR, Q, module docs, or "none"`

(empty)
