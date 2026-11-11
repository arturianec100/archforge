# Module: <name>

Status: planned | in progress | stable
Max 120 lines. Contract only. Implementation details are read from code.

## Purpose
<2-3 lines: what this module is responsible for and what it is NOT>

## Public API
<Link to the header files, e.g. src/<name>/<name>.h. Then 3-10 lines in prose
or a short list: the main types and what each is for. Do not paste signatures
that are in the headers.>

## Dependencies
- Uses: <modules and libs, each with a link>
- Used by: <modules>

## Threading model
<Which threads may call it, what is thread-safe, what is not. Must agree
with docs/constraints.md.>

## Behavior rules
<Numbered list of testable statements about observable behavior,
for example errors, ordering, ownership. Each rule is one line.
Tests are derived from this list.>

## Test strategy
<Free text written by the roadmap author, 2-8 lines: what kind of tests fit
this module and why (pure unit, with fakes, scenario with assets, or none
with a reason). Name the fakes/null implementations that exist for it.>

## Decisions
<Links only: ADR-NNN, Q-NNN.>
