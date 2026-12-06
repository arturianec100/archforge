# Module: input

Max 150 lines. Contract only. Not complete yet: see "Open" at the end.
Headers and .cpp files are written from this doc by an implementation agent, once the doc is complete.

## Requirements (from the human)
- Keyboard, mouse, gamepads and touch come from SDL3 on every platform (ADR-013): confirmed.
- The GUI works with keyboard, mouse, gamepad and touch during every pause, single-player and network: confirmed.
- Input is accepted during the pauses `UserMenu`, `AuthoritativeMatchPause`, `AssetLoading` and `EditorSingleStep`: confirmed.
- Input is dropped during `ExternalAdBreak`, `PlatformBackground`, `RenderContextLost` and `RenderContextRestoring`: confirmed.
- Dropped input is not queued: confirmed.
- The pause mask comes from module clock. Input reads it and decides nothing else about pause: confirmed.

## Purpose
Keyboard, mouse, gamepad and touch events read from SDL3, and the pause filter that drops some of them.
It is NOT the window or fullscreen (platform), NOT the event loop (eventloop), NOT GUI widgets (ui_rml), NOT the pause mask itself (clock).

## Public API
Not written yet. Prose only: input events are read once per turn on the loop thread, after the platform pump (Q-015), and come out in arrival order.

## Consumer summary
For agents of other modules that read input.
- Read input once per turn on the loop thread (B1).
- Input received while a drop reason is set is gone; it is never delivered later (B2, B3).
- Input is delivered during the accepting pauses (B4).
- Which consumers receive input during an accepting pause (GUI only, or game code too): not decided (see Open).
- Threading: loop thread only.

## Threading model
Loop thread only, the same as platform events.

## Behavior rules
- B1: Input events come out in arrival order.
- B2: An event read while a drop reason from B3 is set is discarded. It is not queued and is not delivered later.
- B3: The drop reasons are `ExternalAdBreak`, `PlatformBackground`, `RenderContextLost` and `RenderContextRestoring`. No other reason drops input.
- B4: While an accepting reason is set (`UserMenu`, `AuthoritativeMatchPause`, `AssetLoading`, `EditorSingleStep`), input is delivered to the GUI.
- B5: Keyboard, mouse, gamepad and touch are handled the same way during every pause, except as B2 and B3 say.

## Design rules
- The drop reasons are one constexpr table in input.cpp, indexed by the bit number of `PauseReason`, in the same style as clock. A new reason means one row.
- The mask is read with `clock::pause_mask()` when an event is read. Input does not subscribe to changes.
- No emscripten input callbacks are registered (ADR-013).

## User messages
None.

## Test strategy
Tests use doctest (ADR-010), in tests/input_test.cpp, with the fake `FakeInput` in tests/input_fake.h. It pushes SDL-shaped events without SDL and sets the pause mask through clock's `pause_set`.
- Events come out in arrival order (B1).
- For each drop reason: an event read while it is set is gone, and is not delivered after the reason clears (B2, B3).
- For each accepting reason: the event is delivered to the GUI (B4).
- The same event kinds are handled alike in every pause, except the drop rule (B5).

## Open
- Event kinds and the read call: not written.
- Gamepad and touch events: not written.
- Action mapping: not written.
- Which consumers receive input during an accepting pause (B4): not decided.
- Decisions: ADR-013 (input through SDL3). Q-015 (SDL pump) blocks the read call.
