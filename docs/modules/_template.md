# Module: <name>

Max 120 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
<3-10 lines. Each line: the requirement, then "confirmed" or "suggested by chat".
Written in the human's words. Only the human confirms.>

## Purpose
<2-3 lines: what this module is responsible for and what it is NOT>

## Public API
<3-10 lines in prose: the main types, what each is for, how a caller uses them.
No file list, no signatures: the headers are written from this section.>

## Consumer summary
<5-10 lines, for agents of OTHER modules that only call this module's public API.
Written last, from the rules of this doc. Plain facts only: what each public type is for,
how a caller uses it, the Behavior rules a caller must know (cite the IDs, e.g. B6), and the
threading rule for callers. No requirements, no design rules, no internals.
The pack script copies this section, and only this section, into the packs of modules that
depend on this one (docs/README.md, "Context for agents"). Every fact here must also appear in
the rules above: it is a summary, not a second source.>

## Threading model
<Which threads may call it, what is thread-safe, what is not. Must agree
with docs/constraints.md.>

## Behavior rules
<Testable statements about observable behavior (errors, ordering, ownership).
Each rule is one line with a stable ID: B1, B2, ... IDs are never reused or renumbered;
a deleted rule stays as "B7: removed". Tests and reviews refer to these IDs.>

## Design rules
<Constraints an agent must follow that are not observable behavior: data layouts, formats,
sizes, internal structure, module-local decisions. One line each, no reasons (the reason is in a
global ADR, if there is one). Not for rules that hold for the whole project: those go to an ADR
in docs/decisions.md with "Scope: global". May say "none".>

## User messages
<Optional. Only for a module that can end in an error the player should understand. List the
functions that build player-facing texts (docs/conventions.md, Errors, item 4): name, arguments,
one example text. Delete the section if the module has none.>

## Test strategy
<Written by the architecture chat, 2-8 lines. Tests are written by a separate agent from this doc
and the headers, never from .cpp. Say what kind of tests fit this module and why (pure unit,
with fakes, scenario with assets, or none with a reason). Name the fakes or null implementations
that exist for it or must be written.>

## Decisions
<Links only: global ADR-NNN, Q-NNN. A module has no ADRs of its own.>

