# Templates of records inside shared files

Format of entries that live in one file together with other entries. Templates of whole files
(module, lib) are the _template.md files next to them. Rules of when and who writes an
entry are in docs/lifecycle.md; here is only the form. Line labels: bold with a colon, and two
spaces at the end of a field line where the file already does that.

## ADR (two entries with one ID, in two files)
A global decision has two entries with the same ID. Neither file repeats the other
(docs/README.md, "If it fits two places"). The rule text is in docs/decisions.md; the reasons
are in docs/decisions-why.md, which agent packs never include.

Index line (docs/decisions.md): `| ADR-NNN | <title> | <status> | <modules> |`
status: accepted | recommendation | superseded by ADR-NNN | rejected

Rule entry (docs/decisions.md):

    ## ADR-NNN: <title>
    <rule lines: what the code must do or must never do. Max 10 lines. No reasons, no options.>
    <only for a recommendation or a named module departure: one line naming it>

Reason entry (docs/decisions-why.md):

    ## ADR-NNN: <title>

    **Status:** accepted | recommendation | superseded by ADR-NNN | rejected

    **Closes:** Q-NNN (only if this ADR decides a question)

    **Replaces:** ADR-NNN (only if it replaces one)

    **Amended:** <date and what changed> (optional)

    **Scope:** global (only where the entry carries it)

    **Context:** <2-4 lines: what problem forced the decision>

    **Why:** <2-4 lines, tied to constraints or vision>

    **Rejected:** <one line: "A (reason); B (reason)", or "none">

    **Revisit if:** <observable condition, or "never">

Superseded ADR: its rule entry is deleted from docs/decisions.md (the index line stays). Its reason
entry keeps only the Status line and one line:

    **Reason of supersede:** <one line>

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
