# Module: eventloop

**Status:** planned
Max 120 lines. Contract only. Implementation details are read from code.

## Requirements (from the human)
- The game never writes the loop: it gives a frame function and the loop calls it: confirmed.
- run() is called from main() of an executable, never from a library. Desktop: it holds the
  `while` and returns when the loop quits. Wasm: it registers the callbacks and returns at once: confirmed.
- Browser: a thin wrapper over the emscripten callback. Other platforms: own implementation (may use
  libraries), same API, about the same behavior: confirmed. These differences live here, not in an ADR.
- Desktop, unlike wasm: one io thread does async io. The exception to the thread ban is in
  docs/constraints.md. The main target is wasm32 without SharedArrayBuffer, so every feature
  must work without that thread: confirmed.
- The API follows the browser JavaScript event loop, so one short "JS to arf" list serves any LLM.
  JS promises are not copied: confirmed.
- post, postDelayed, postRepeated, postFrame; every one callable and cancellable from any thread: confirmed.
- Coroutines: Task<T> template (T may be void), lazy start, [[nodiscard]]: confirmed.
- The set of awaiters is open: a game adds its own without changing the engine: confirmed.
- Analogs of Promise.all, allSettled, any, race: confirmed.
- A discarded (destroyed while suspended) coroutine causes no UB and no leak: confirmed.
- Time values are `Duration` from common (int64 nanoseconds): confirmed.
- A fake loop for tests with a manual step() and the fake clock: suggested.

## Purpose
The main event loop, timers, coroutines and the io thread of the desktop, one API for all platforms.
It is NOT window or input (platform), NOT file reading (vfs) and NOT time (clock).

## Public API
Headers: not written yet (interface-first, later topic).
- Free functions in `arf::eventloop` (ADR-007). Callbacks are `move_only_function<void()>` (common).
- `run(frame)`: the frame function is taken by value (name: default).
- `post(fn)`, `postDelayed(duration, fn)`, `postRepeated(duration, fn)`, `postFrame(fn)`: each
  returns `Handle<TimerTag>`; `cancel(handle)` returns bool (B7).
- `Task<T>`; `spawn(task)` hands it to the loop. Awaiters `delay(duration)`, `nextFrame()`, an io
  result; combinators `all`, `race`, `any` (names: default). A helper resumes a coroutine on the
  loop thread, so a game awaiter needs only its subscription code.
- A hook run at the start of every loop turn; platform pumps window events with it (name: default).

## Dependencies
- **Uses:** [common](common.md), clock (doc not written yet), [logging](logging.md)
- **Used by:** [platform](platform.md), loading modules (not designed yet)

## Threading model
- wasm: one thread; the loop runs on the emscripten callback.
- desktop: the main thread runs the loop; the io thread posts its completions back with `post`.
- post, postDelayed, postRepeated, postFrame and cancel: any thread. Everything else: the loop thread.

## Behavior rules
- B1: A callback or coroutine continuation runs on the loop thread, on every platform, including
  the completion of an async io operation (suggested).
- B2: Callbacks given to `post` run in the order of posting (suggested).
- B3: A `postDelayed` callback runs no earlier than its delay on the clock module's time. With the
  fake clock a test advances time and the timers fire (suggested).
- B4: A `postRepeated` callback repeats until cancelled (suggested).
- B5: A `postFrame` callback runs once, before the next frame function (suggested).
- B6: A Task does not run until it is awaited or spawned (suggested).
- B7: `cancel` returns true if the callback will never run, false if it is running, has run or the
  handle is stale (not a violation). A running callback is not interrupted. A cancel inside its own
  `postRepeated` callback stops further runs (suggested).
- B8: Destroying a suspended Task frees its frame, runs destructors of its locals, runs none of its
  code and cancels what it waited for. Pending Tasks are destroyed the same way at shutdown (suggested).
- B9: Every awaiter cancels its subscription in its destructor, game awaiters too (suggested).
- B10: `all` returns the results of all tasks; `allSettled` is the same function (suggested).
- B11: `race` returns the result of the first finished task; the others are destroyed (B8) (suggested).
- B12: `any` takes Tasks of `expected<T, E>`: the first success, or all errors if none; the rest are destroyed (suggested).
- B13: On wasm run() returns at once, so objects on the stack of main() are destroyed while the loop goes
  on; the game keeps its state in objects that outlive main() (suggested, verify with emcc).

## Design rules
- Web: no own loop logic, only the emscripten callback. Desktop: own loop and one io thread.
- A Task owns its coroutine frame and destroys it if the coroutine did not finish.
- `unhandled_exception` of the promise, if the compiler needs it, calls `check` (verify).
- Coroutines under emcc with -fno-exceptions work (ADR-008).

## JS to arf (guide for LLMs that write game code)
Names are defaults until the header exists. All functions are in `arf::eventloop`.

| JavaScript | arf | Difference |
|---|---|---|
| `queueMicrotask(f)`, `setTimeout(f, 0)` | `post(f)` | no microtasks; later loop turn, posting order |
| `setTimeout(f, ms)` | `postDelayed(ms, f)` | duration first (`Duration`); returns a handle |
| `setInterval(f, ms)` | `postRepeated(ms, f)` | returns `Handle<TimerTag>` |
| `clearTimeout(id)`, `clearInterval(id)` | `cancel(handle)` | any thread; returns bool |
| `requestAnimationFrame(f)` | `postFrame(f)` | one-shot; no timestamp, use `arf::clock::now()` |
| `await sleep(ms)` | `co_await delay(ms)` | inside a function that returns `Task<T>` |
| `await` the next frame | `co_await nextFrame()` | same |
| `Promise.all`, `allSettled` | `all(tasks)` | no rejection; failures are values (`expected`) |
| `Promise.race`, `Promise.any` | `race(tasks)`, `any(tasks)` | the losers are destroyed, not left running |
| `Promise`, `.then`, `async` function | `Task<T>` | lazy: runs only after `co_await` or `spawn` |
| `addEventListener(...)` | none | platform: read the event queue once per frame |
| `window.onload` | `run(frame)` in `main()` | |

Differences to remember:
- Captures are explicit: `[x = std::move(x)]`. Never capture a local by reference in a callback that runs later.
- A coroutine must not be a capturing lambda (the captures die with the lambda): use a function and pass arguments by value.
- No exceptions, no `try`/`catch` (ADR-005): failures are `optional`, `expected` or `check`.
- Loop timers run in real time; pausing the game is the game's business, not the loop's.
- Destroying a `Task` cancels whatever it waits for (B8).

```cpp
// JS: async function countdown(n) { while (n > 0) { show(n); await sleep(1000); n--; } }
Task<void> countdown(int n) {
    while (n > 0) {
        show(n);
        co_await delay(1000ms);
        --n;
    }
}
```

## Test strategy
To be written by the roadmap chat.

## Decisions
ADR-005, ADR-007, ADR-008
