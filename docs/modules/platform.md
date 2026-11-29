# Module: platform

Max 120 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- One module for window, lifecycle, graphics context and platform events. Keyboard, mouse, gamepads and sensors are in module `input`: confirmed.
- Desktop: SDL3 creates the window and the graphics context (approved by the human): confirmed.
- Browser: the window is the canvas named in config; events come from the browser through `jsbridge`: confirmed.
- Platform reports events and does not decide reactions. What to pause, and after what delay, is app code that uses eventloop timers and the clock pause mask: confirmed.
- Event kinds are an open set. A module adds its own kinds by deriving from `Event`: confirmed.
- `pause_requested` and `resume_requested` carry a `source` (visibility, focus, portal): confirmed.
- Graphics context events are here, not in `input` or the renderer: confirmed.

## Purpose
Window, lifecycle events, graphics context events, and the base `Event` type with the queue.
It is NOT the event loop (eventloop), NOT input devices (input), NOT portal SDK events (browser_games_portal),
NOT JS calls (jsbridge), NOT the pause mask (clock).

## Public API
- `Event`: base class, non-copyable, virtual destructor. `kind()` returns a `hashed_string` (common). Each kind is a class with a static `kind_id()`. Code checks `kind()` and then uses `static_cast`; no RTTI.
- `Event::window`: `Handle<WindowTag>`. Invalid for app-wide events (B24).
- `Window`: a class. `create_window(WindowConfig)` returns `expected<Window, WindowError>`. The window owns its graphics context. Several windows are allowed (B26).
- `take_events()`: returns the queued events as `std::vector<std::unique_ptr<Event>>` and removes them from the queue (B10).
- `push_event(std::unique_ptr<Event>)`: for modules that report events (browser_games_portal, jsbridge sink).
- Kinds: `WindowResized` (width, height in physical pixels), `QuitRequested`, `PauseRequested` (source), `ResumeRequested` (source), `GraphicsContextLost`, `GraphicsContextRestored`.
- `PauseSource`: enum class of bit values for visibility, focus and portal. Values are combined with helper functions; no integer literal masks in code.

## Consumer summary
For agents of other modules that read window, pause or graphics context events.
- Read events once per frame with `take_events()`. The caller owns the returned events (B10).
- Events come out in arrival order (B9).
- `PauseRequested` and `ResumeRequested` carry a `source`. The app decides what to pause and when (B12).
- `GraphicsContextLost` arrives before any frame that would draw with the lost context (B11).
- Each `Event` has a `kind()`; compare it with the kind's `kind_id()` before `static_cast` (Public API).
- Threading: loop thread only.

## Threading model
Window, `take_events()`, `push_event()` and graphics context events are used from the loop thread only. In the browser, JS callbacks run on that same thread.

## Behavior rules
- B9: Events are returned in the order they arrived.
- B10: `take_events()` removes the events it returns.
- B11: `GraphicsContextLost` is queued before any frame that would draw with the lost context.
- B12: Pause and resume events are queued in the order the browser or the desktop sends them; their `source` is kept.
- B13: Browser: the window is the canvas named in config. If the canvas or the context is missing, `create_window` returns an error; it is not a violation.
- B14: Browser: buffer size is the canvas CSS size times min(devicePixelRatio, `max_device_pixel_ratio` from config). Default for `max_device_pixel_ratio` is 2, not measured on the reference device.
- B15: At most one `WindowResized` per frame, carrying the last size.
- B16: Browser: a fullscreen request succeeds only inside a user gesture. If refused, the call returns false and no event is queued.
- B17: Browser: a hidden tab queues `PauseRequested` with source visibility; a shown tab queues `ResumeRequested` with source visibility.
- B18: Browser: closing the tab is not reported and cannot be cancelled.
- B19: Desktop: the window is created from config (title, size, resizable, windowed or borderless). Exclusive fullscreen is not supported.
- B20: Desktop: the close button queues `QuitRequested`. The platform does not close or block the window; the app calls `quit()` from eventloop.
- B21: Desktop: sizes and positions are in physical pixels.
- B22: Desktop: losing focus queues `PauseRequested` with source focus; gaining it queues `ResumeRequested` with source focus.
- B23: Desktop: vsync comes from config; default is on.
- B24: An event from a window carries that window's handle. App-wide events carry an invalid handle.
- B25: Editor: same API. The close button queues `QuitRequested`; the editor shows its own unsaved-changes dialog. Whether the editor pauses on focus loss is decided by editor code, not by this module.
- B26: Several `Window` objects may exist. Each has its own handle and its own graphics context.

## Design rules
- Desktop: SDL3 creates the window and the graphics context. Events are pumped from a callback registered with `on_turn_begin` (eventloop, B31), before clocks advance.
- Browser: no event pumping. Events arrive through the sink set in jsbridge, which calls `push_event`.
- Each module's event kinds live in that module's header. Platform does not know the kinds of other modules.
- Engine modules contain no code that only the editor uses. Behavior that differs between game and editor is passed as fields of a config struct that the app fills in.
- No integer literal masks: `PauseSource` values are used by name.

## User messages
None.

## Test strategy
Tests use doctest (ADR-010), in tests/platform_test.cpp, with a null window (no GPU, no real window).
- Push one event of each kind through `push_event`; check the kinds and their `source` (B12).
- Check that events come back in order (B9) and that a second `take_events()` returns nothing (B10).
- Call the resize path several times in one frame; check one `WindowResized` with the last size (B15).
- Create two null windows; check their handles differ and events carry the right handle (B24, B26).
Browser rules (B13, B14, B16–B18) and desktop SDL rules (B19–B23) are checked by hand on the reference device and desktop, not in doctest.

## Decisions
None global. SDL3 is an approved library; its rules are in Design rules, not in an ADR.

