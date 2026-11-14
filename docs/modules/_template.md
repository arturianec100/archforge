# Module: <name>

**Status:** planned | in progress | stable
Max 120 lines. Contract only. Implementation details are read from code.

## Requirements (from the human)
<3-10 lines. Each line: the requirement, then "confirmed" or "suggested by chat".
Written in the human's words. Only the human confirms.>

## Purpose
<2-3 lines: what this module is responsible for and what it is NOT>

## Public API
<Link to the header files, e.g. src/<name>/<name>.h. Then 3-10 lines in prose
or a short list: the main types and what each is for. Do not paste signatures
that are in the headers.>

## Dependencies
- **Uses:** <modules and libs, each with a link>
- **Used by:** <modules>

## Threading model
<Which threads may call it, what is thread-safe, what is not. Must agree
with docs/constraints.md.>

## Behavior rules
<Testable statements about observable behavior (errors, ordering, ownership).
Each rule is one line with a stable ID: B1, B2, ... IDs are never reused or renumbered;
a deleted rule stays as "B7: removed". Tests and roadmap acceptance criteria refer to these IDs.>

## Design rules
<Constraints an agent must follow when writing this module that are not observable behavior:
data layouts, formats, sizes, internal structure, module-local decisions. One line each, no
reasons (the reason is in an ADR, if there is one). Not for rules that hold for the whole
project: those go to docs/decisions-digest.md. May be empty.>

## User messages
<Optional. Only for a module that can end in an error the player should understand. List the functions
that build player-facing texts (ADR-005): name, arguments, one example text. Delete the section
if the module has none.>

## Test strategy
<Free text written by the roadmap author, 2-8 lines: what kind of tests fit
this module and why (pure unit, with fakes, scenario with assets, or none
with a reason). Name the fakes/null implementations that exist for it.>

## Decisions
<Links only: ADR-NNN, Q-NNN.>
