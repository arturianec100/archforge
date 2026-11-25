# Module: platform

Max 120 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- One module for window, lifecycle, graphics API context and platform events, split inside by files; keyboard, mouse, gamepads and sensors are in module `input`: confirmed (modules/README.md).
  The event loop is a separate module, eventloop (modules/eventloop.md): confirmed.
- Browser: the window comes from the browser. Other platforms: own implementation (may use libraries) with the same API and about the same behavior: confirmed.
- These platform differences live in this module doc: confirmed.
- Window and lifecycle events: a queue the game reads once per frame: confirmed.
- Pause and resume from a portal arrive as events in that queue: confirmed.
- On desktop the window events are pumped at the start of every loop turn, through a hook registered in eventloop: suggested.
- Events for the first game: window size changed, Site SDK pause and unpause requested, Site SDK ad shown and hidden (implicit or explicit pause), graphics API context lost and restored (WebGL now, WebGPU later): confirmed.
- Graphics API events live in this module, not in `input` or the renderer: confirmed.

## Purpose
Window, lifecycle (pause, resume, quit), graphics API context and the platform event queue, with one API for all platforms.
It is NOT the event loop (eventloop), NOT input devices (input), NOT file reading (vfs) and NOT time (clock).

## Public API
Headers: not written yet (interface-first, later topic).
- Platform events: one queue read once per frame. Kinds (names: default): `window_resized`, `pause_requested`, `resume_requested`, `ad_shown`, `ad_hidden`, `graphics_api_lost`, `graphics_api_restored`.
- A null window and injected events for tests (suggested).

## Consumer summary
For agents of other modules that react to window, pause or graphics context changes. Facts only; the rules below state them.
- Read the platform event queue once per frame. Reading removes the events read (B10).
- Events come out in arrival order (B9).
- `graphics_api_lost` arrives before any frame that would draw with the lost context (B11).
- Pause and ad events come in the order the browser sends them; the game decides how to pause (B12).
- Threading: window, the queue and graphics context events are used from the loop thread only (Threading model).

## Threading model
- Window, the event queue and graphics API context events are used from the loop thread only (suggested).

## Behavior rules
- B1-B8: removed (moved to modules/eventloop.md).
- B9: Events are read in the order they arrived (suggested).
- B10: Reading the queue once per frame removes the events that were read (suggested).
- B11: `graphics_api_lost` is queued before any frame that would draw with the lost context (suggested).
- B12: Pause and ad events are queued in the order the browser sends them; the game decides how to pause (suggested).

## Design rules
- Web: window, pause/resume and graphics API context events come from the browser; no own event pumping.
- Desktop: events are pumped from the window library at the start of every loop turn.

## User messages
None.

## Test strategy
To be written by the architecture chat.

## Decisions
none

