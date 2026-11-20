# Module: platform

**Status:** planned
Max 120 lines. Contract only. Implementation details are read from code.

## Requirements (from the human)
- One module for window, input and lifecycle, split inside by files: confirmed (modules/README.md).
  The event loop is a separate module, eventloop (modules/eventloop.md): confirmed.
- Browser: window and input come from the browser. Other platforms: own implementation (may use
  libraries) with the same API and about the same behavior: confirmed.
- These platform differences live in this module doc, not in a global ADR: confirmed.
- Window and input events: a queue the game reads once per frame: confirmed.
- Pause and resume from a portal arrive as events in that queue: confirmed.
- On desktop the window events are pumped at the start of every loop turn, through a hook
  registered in eventloop: suggested.

## Purpose
Window, input, lifecycle (pause, resume, quit) and the event queue, with one API for all platforms.
It is NOT the event loop (eventloop), NOT file reading (vfs) and NOT time (clock).

## Public API
Headers: not written yet (interface-first, later topic).
- Input and window events: one queue read once per frame (types not designed yet).
- A null window for tests (suggested).

## Dependencies
- **Uses:** [eventloop](eventloop.md), [common](common.md)
- **Used by:** not designed yet

## Threading model
- Window, input and the queue are used from the loop thread only (suggested).

## Behavior rules
- B1-B8: removed (moved to modules/eventloop.md and renumbered there).
- B9: Events are read in the order they arrived (suggested).
- B10: Reading the queue once per frame removes the events that were read (suggested).

## Design rules
- Web: window, input and pause/resume come from the browser; no own event pumping.
- Desktop: events are pumped from the window library at the start of every loop turn.

## Test strategy
To be written by the roadmap chat.

## Decisions
none
