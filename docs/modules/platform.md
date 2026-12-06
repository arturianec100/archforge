# Module: platform

Max 150 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- One module for window, lifecycle and the platform event queue. Keyboard, mouse and touch are in module `input` (ADR-013): confirmed.
- The graphics context is created and owned by the renderer, not by platform: confirmed (2026-11-29). verify: the old label "decision C" pointed at Q-013 option C, which ADR-013 does not take; the ownership line stands.
- Desktop: SDL3 creates the window. Browser: the window is the canvas named in config: confirmed.
- Desktop fullscreen comes from config at window creation. It is borderless windowed on every OS; exclusive fullscreen is not used: confirmed.
- Browser fullscreen is entered only by a click or touch on a fullscreen button, never on its own, because portals block games that do otherwise: confirmed. Where the button lives: Q-014.
- Browser canvas and context-loss callbacks use the emscripten C API from this module, not JS text: suggested (verify).
- Platform reports events and decides no reactions. What to pause, and after what delay, is app code that uses eventloop timers and the clock pause mask: confirmed.
- Event kinds are an open set. A module adds its own kinds by deriving from `Event`: confirmed.
- `pause_requested` and `resume_requested` carry a `source` (visibility, focus, portal): confirmed.
- Graphics context loss and restoration are event kinds defined here. Whoever detects the loss pushes them: confirmed.

## Purpose
Window, lifecycle events, graphics context loss events, and the base `Event` type with the queue.
It is NOT the event loop (eventloop), NOT input devices (input), NOT the graphics context or drawing (renderer), NOT portal SDK events (browser_games_portal), NOT the pause mask (clock).

## Public API
- `Event`: base class, non-copyable, virtual destructor. `kind()` returns a `hashed_string` (common). Each kind is a class with a static `kind_id()`. Code checks `kind()` and then uses `static_cast`; no RTTI.
- `Event::window`: `Handle<WindowTag>`. Invalid for app-wide events (B24).
- `Window`: a class. `create_window(WindowConfig)` returns `expected<Window, WindowError>`. The window owns no graphics context. Several windows are allowed (B26).
- `Window::sdl_window()`: returns `SDL_Window*`. Exists only in desktop builds. The renderer uses it to create its context.
- `Window::canvas_selector()`: returns `std::string_view`, the CSS selector of the canvas from config. Exists only in web builds.
- `take_events()`: returns the queued events as `std::vector<std::unique_ptr<Event>>` and removes them from the queue (B10).
- `push_event(std::unique_ptr<Event>)`: for modules that report events (renderer, browser_games_portal, the web callbacks of this module).
- Kinds: `WindowResized` (width, height in physical pixels), `QuitRequested`, `PauseRequested` (source), `ResumeRequested` (source), `GraphicsContextLost`, `GraphicsContextRestored`.
- `PauseSource`: enum class of bit values for visibility, focus and portal. Values are combined with helper functions; no integer literal masks in code.

## Consumer summary
For agents of other modules that read window, pause or graphics context events, or that create a graphics context.
- Read events once per frame with `take_events()`. The caller owns the returned events (B10).
- Events come out in arrival order (B9).
- `PauseRequested` and `ResumeRequested` carry a `source`. The app decides what to pause and when (B12).
- Each `Event` has a `kind()`; compare it with the kind's `kind_id()` before `static_cast` (B27).
- The renderer creates its graphics context from `sdl_window()` on desktop or `canvas_selector()` on web. It reports loss and restoration with `push_event` (B30).
- `GraphicsContextLost` arrives before any frame that would draw with the lost context (B30).
- Browser fullscreen is requested only from a fullscreen button's click or touch handler (B16).
- Threading: loop thread only.

## Threading model
Window, `take_events()` and `push_event()` are used from the loop thread only. In the browser, JS and emscripten callbacks run on that same thread.

## Behavior rules
- B1-B8: removed (moved to modules/eventloop.md).
- B9: Events are returned in the order they arrived.
- B10: `take_events()` removes the events it returns.
- B11: removed (replaced by B30).
- B12: Pause and resume events are queued in the order the browser or the desktop sends them; their `source` is kept.
- B13: Browser: the window is the canvas named in config. If the canvas is missing, `create_window` returns an error; it is not a violation.
- B14: Browser: buffer size is the canvas CSS size times min(devicePixelRatio, `max_device_pixel_ratio` from config). Default for `max_device_pixel_ratio` is 2, not measured on the reference device.
- B15: At most one `WindowResized` per frame, carrying the last size.
- B16: Browser: fullscreen is requested only from the click or touch handler of the fullscreen button (Q-014); the platform does not check the gesture, and a call from elsewhere is a caller error that is not checked (changed). Measured: a touch in Android Chrome gave `true` for SDL fullscreen (spike F5, 2026-12-02). Desktop Chrome not measured (verify).
- B17: Browser: a hidden tab queues `PauseRequested` with source visibility; a shown tab queues `ResumeRequested` with source visibility.
- B18: Browser: closing the tab is not reported and cannot be cancelled.
- B19: Desktop: the window is created from config (title, size, resizable, windowed or borderless, fullscreen). Fullscreen means borderless windowed; exclusive fullscreen is not used (changed).
- B20: Desktop: the close button queues `QuitRequested`. The platform does not close or block the window; the app calls `quit()` from eventloop.
- B21: Desktop: sizes and positions are in physical pixels.
- B22: Desktop: losing focus queues `PauseRequested` with source focus; gaining it queues `ResumeRequested` with source focus.
- B23: Desktop: vsync comes from config; default is on.
- B24: An event from a window carries that window's handle. App-wide events carry an invalid handle.
- B25: Editor: same API. The close button queues `QuitRequested`; the editor shows its own unsaved-changes dialog. Whether the editor pauses on focus loss is decided by editor code, not by this module.
- B26: Several `Window` objects may exist. Each has its own handle.
- B27: `kind()` of an event equals the `kind_id()` of its class. The ids of all shipped kinds are distinct (default).
- B28: `push_event(nullptr)` is a caller violation: `ARF_CHECK` logs and the call does nothing (default).
- B29: Desktop: if SDL cannot create the window, `create_window` returns `WindowError` and queues no events (default).
- B30: `GraphicsContextLost` and `GraphicsContextRestored` are pushed by whoever detects the loss: the renderer on desktop, this module on web (B31). Each is queued before the first frame that would draw with the lost context or after restoration, in arrival order (default; the origin is the former B11).
- B31: Browser: the canvas WebGL context loss and restoration callbacks of the emscripten C API push `GraphicsContextLost` and `GraphicsContextRestored` (verify the callback names and whether the loss default must be cancelled for restoration to work).

## Design rules
- Desktop: SDL3 creates the window. Window events are pumped from a callback registered with `on_turn_begin` (eventloop, B31), before clocks advance (proposed; the pump call is Q-015).
- Browser: window and context-loss events come from emscripten C API callbacks registered in this module. Those callbacks only call `push_event`.
- No graphics library calls in this module: no GL, WebGL, WebGPU, Diligent. The renderer owns all of them.
- JS text (`EM_ASM`, `EM_JS`) is not used here; it belongs to module jsbridge.
- Each module's event kinds live in that module's header. Platform does not know the kinds of other modules.
- Engine modules contain no code that only the editor uses. Behavior that differs between game and editor is passed as fields of a config struct that the app fills in.
- No integer literal masks: `PauseSource` values are used by name.

## User messages
None.

## Test strategy
Tests use doctest (ADR-010), in tests/platform_test.cpp, with the fake `NullWindow` in tests/platform_fake.h. The fake creates no GPU context, no real window and makes no SDL or emscripten calls. It can push any event kind through `push_event`, which lets the test act as the renderer.
- Push one event of each kind through `push_event`; check the kinds and their `source` (B12).
- Check that each kind's `kind()` equals its `kind_id()`, and that the list of shipped kinds has no duplicate ids (B27).
- Call `push_event(nullptr)`; check that the queue is unchanged and that the process goes on (B28). This does not test a trap, because `ARF_CHECK` never traps (ADR-009).
- Push `GraphicsContextLost` then `GraphicsContextRestored`; check they come back in that order with one `take_events()` (B30, B9).
- Check that a second `take_events()` returns nothing (B10).
- Call the resize path several times in one frame; check one `WindowResized` with the last size (B15).
- Create two null windows; check their handles differ and events carry the right handle (B24, B26).
Browser rules (B13, B14, B16–B18, B31) and desktop SDL rules (B19–B23, B29) are checked by hand on the reference device and desktop, not in doctest.

## Decisions
ADR-013 (input through SDL3; closes Q-013). Open: Q-002 (renderer, blocks the triangle, not this module), Q-014 (fullscreen button), Q-015 (SDL pump).
