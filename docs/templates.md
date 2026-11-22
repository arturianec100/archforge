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

    **Decision:** <1-3 lines, imperative>

    **Why:** <2-4 lines, tied to constraints or vision>

    **Rejected:** <options not chosen, one line: "A (reason); B (reason)", or "none">

    **Revisit if:** <observable condition, or "never">

## Open question (docs/open-questions.md)
Max 8 lines.

    ### Q-NNN: <question as one sentence>
    **Asked:** YYYY-MM-DD
    **Blocks:** <roadmap tasks, modules, or "nothing yet">
    **Options:** <A> / <B> / <C>
    **How to decide:** <experiment, measurement, or "human choice"> and what result picks which option
    **Leaning:** <option or "none">

## Module list line (docs/modules/README.md)

Table row with three columns: name, purpose, depends on.

    | <name> | <purpose, one short phrase> | <depends on> |

depends on: module and lib names separated by commas, or "none". The only place of dependencies: module docs do not repeat them.

## Roadmap index (docs/roadmap/_INDEX.md)
Phase row: `| P<N> | <name> | <status> | <note> |`
status: exactly one of not started, in progress, done.
Module row: `| <module> | <status> | <note> |`
status: exactly one of not designed, designed, headers, implemented, tested.
Next line: `<module> | why now | blocked by: <ADR, Q, module docs, or "none">`
