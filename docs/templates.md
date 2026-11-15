# Templates of records inside shared files

Format of entries that live in one file together with other entries. Templates of whole files
(module, lib, stage) are the _template.md files next to them. Rules of when and who writes an
entry are in docs/lifecycle.md; here is only the form. Line labels: bold with a colon, and two
spaces at the end of a field line where the file already does that.

## ADR entry (docs/decisions.md)
Index line: `| ADR-NNN | <title> | accepted | <modules> |`

    ## ADR-NNN: <title>

    **Status:** accepted | superseded by ADR-NNN | rejected
    **Date:** YYYY-MM-DD
    **Closes:** Q-NNN (or "none")
    **Affects:** <modules/<name>.md, libs/<name>.md, constraints.md>
    **Scope:** global | module <name>

    **Context:** <2-4 lines: what problem forced the decision>

    **Options considered:**
    - <A>: <one line pro/con>
    - <B>: <one line pro/con>

    **Decision:** <1-3 lines, imperative>

    **Why:** <2-4 lines, tied to constraints or vision>

    **Consequences:** <what becomes easier, what becomes harder; docs that must change>

    **Revisit if:** <observable condition, or "never">

## Digest block (docs/decisions-digest.md)
Only for an ADR of scope global. At most 8 lines. No reasons, options or dates.

    ## ADR-NNN <short title> [modules]
    - <imperative rule: "use A, not B" | "use C instead of D" | "do not E">

## Open question (docs/open-questions.md)
Max 8 lines.

    ### Q-NNN: <question as one sentence>
    **Asked:** YYYY-MM-DD
    **Blocks:** <roadmap tasks, modules, or "nothing yet">
    **Options:** <A> / <B> / <C>
    **How to decide:** <experiment, measurement, or "human choice"> and what result picks which option
    **Leaning:** <option or "none">

## Module list line (docs/modules/README.md)

Table row with four columns: name, purpose, status, depends on.

    | <name> | <purpose, one short phrase> | <status> | <depends on> |

status: exactly one of planned, in progress, stable.
depends on: module and lib names separated by commas, or "none".

## Roadmap index (docs/roadmap/_INDEX.md)
Phase row: `| P<N> | <name> | <status> | <stages> | <note> |`
status: exactly one of not started, planned, done.
Candidates line: `P<N> [part of the phase] | why now | blocked by: <ADR, Q, module docs, or "none"> `
