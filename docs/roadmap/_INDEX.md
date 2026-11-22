# Roadmap index

Max 60 lines. Status of the phases of docs/roadmap/_GLOBAL_ROADMAP.md, of the modules, and the
order of work. The global roadmap owns the phase text and the dependencies (its section 4); this
file owns status only. Phase names are copied here for reading; if they differ, the global roadmap wins.
The module is the unit of work. Who updates what: docs/lifecycle.md, sections 1 and 2.
Row forms: docs/templates.md.

**Phase status:** not started | in progress | done.
**Module status:** not designed | designed (doc with Behavior rules and Test strategy) | headers | implemented | tested.

| Phase | Name | Status | Note |
|---|---|---|---|
| P0 | Foundation & Harness | done | Size checks, formatting, sanitizers. Local CI builds and tests headlessly for Linux and Emscripten; format and ASan/UBSan presets work |
| P1 | Core Runtime & Platform | in progress | |
| P2 | Reflection, Serialization & VFS | not started | |
| P3 | Rendering Foundation | not started | |
| P4 | Asset Pipeline (Cooker) | not started | |
| P5 | Scene & ECS Layer | not started | |
| P6 | Physics (Jolt) | not started | |
| P7 | Animation & Audio | not started | |
| P8 | Stylized Rendering Features | not started | |
| P9 | UI Framework (RmlUI + React-like) | not started | |
| P10 | Editor | not started | |
| P11 | Gameplay Micro-Framework | not started | |
| P12 | Web Release Readiness | not started | |
| P13 | Game 1 Vertical Slice → Ship | not started | |

| Module | Status | Note |
|---|---|---|
| common | designed | verify: headers or implementation may already exist, the human sets the status |
| clock | not designed | |
| logging | designed | |
| resources | designed | |
| eventloop | designed | |
| memory | not designed | late, before the first game |
| tasks | not designed | later |
| platform | designed | |

## Next
**Ordered:** which module to work on next. The human edits this list ("next B, not A").
**Line format:** `<module> | why now | blocked by: ADR, Q, module docs, or "none"`

(empty)
