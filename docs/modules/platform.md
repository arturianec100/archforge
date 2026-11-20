# Module: platform

**Status:** planned
Max 120 lines. Contract only. Implementation details are read from code.

## Requirements (from the human)
- One module for window, input, lifecycle and event loop, split inside by files: confirmed (modules/README.md).
- In the browser the event loop is a thin wrapper over the emscripten callback: confirmed.
- On other platforms: own implementation (may use libraries) with the same API and about the same behavior: confirmed.
- On desktop, unlike wasm, a dedicated thread does async io operations: confirmed.
  The thread-ban exception is in docs/constraints.md (Threading).
- The main target is wasm32 without SharedArrayBuffer: every engine feature must work there
  without the io thread: confirmed.
- These platform differences live in this module doc, not in a global ADR: confirmed.
- The game never writes the loop: it gives a frame function and the loop calls it. On desktop
  run() holds the `while` inside the module: suggested.
- The API is modeled on the browser JavaScript event loop (setTimeout, setInterval,
  requestAnimationFrame), so that one short "JS to arf" conversion list can be given to any LLM: confirmed.
- Level: functions posted to the loop, delayed, repeating and per-frame, plus C++20 coroutines
  (co_await a delay, a frame or an io result): confirmed. JS promises are not copied.
- A discarded (destroyed while suspended) coroutine causes no UB and no leak: confirmed.
- Window and input events: a queue the game reads once per frame: confirmed.
- Pause and resume from a portal arrive as events of the loop: confirmed.
- Names (default): post, postDelayed (chosen by the human), postEvery (setInterval), postFrame (requestAnimationFrame).

## Purpose
Window, input, lifecycle and the main event loop, with one API for all platforms.
It is NOT file reading (vfs) and NOT time (clock).

## Public API
Headers: not written yet (interface-first, later topic).
- Free functions in `arf::platform` (ADR-007). Callback type: `move_only_function<void()>` (common).
- `post(fn)`, `postDelayed(duration, fn)`, `postEvery(duration, fn)`, `postFrame(fn)` (names: default).
- A repeating timer returns `Handle<TimerTag>` for cancel; the others return nothing (default).
- Coroutines: return type `Task`; awaiters for a delay, the next frame and an async io result (names: default).
- Input and window events: one queue read once per frame (types not designed yet).
- A fake loop for tests with a manual `step()` and the fake clock (suggested).

## Dependencies
- **Uses:** to be set
- **Used by:** not designed yet

## Threading model
- wasm: one thread. The loop runs on the emscripten callback.
- desktop: the main thread runs the loop; one io thread does async io.
- Which threads may call the module: `post` from any thread, the rest from the loop thread (B2).

## Behavior rules
- B1: A completion callback of an async io operation runs on the thread of the event loop,
  on every platform (suggested).
- B2: `post` is the only function callable from another thread; its callback runs on the loop
  thread (suggested).
- B3: Callbacks given to `post` run in the order of posting (suggested).
- B4: A `postDelayed` callback runs no earlier than its delay on the clock module's time. With the
  fake clock a test advances time and the timers fire (suggested).
- B5: A `postEvery` callback repeats until cancelled; a cancel inside its own callback stops
  further runs (suggested).
- B6: A `postFrame` callback runs once, before the next frame function (suggested).
- B7: Destroying a suspended coroutine `Task` frees its frame, runs destructors of its locals, runs
  none of its code and cancels what it waited for. Pending coroutines are destroyed the same way
  at loop shutdown (suggested).

## Design rules
- Web: a thin wrapper over the emscripten callback, no own loop logic.
- Other platforms: an own implementation with the same API and about the same behavior;
  libraries may be used inside (not chosen yet).
- Desktop: a dedicated io thread for async io.
- A coroutine `Task` owns its frame and destroys it in its destructor if the coroutine did not finish.
- The promise's `unhandled_exception`, if the compiler needs it, calls `check` (verify).
- Whether coroutines work under emcc with -fno-exceptions: Q-018 (verify).

## Test strategy
To be written by the roadmap chat.

## Decisions
Q-018
