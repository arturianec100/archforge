# Module: eventloop

Max 120 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- The game never writes the loop: it registers stage functions (`on_frame`, `on_fixed`) and the loop calls them: confirmed.
- run() is called from main() of an executable, never from a library. Desktop: it holds the `while` and returns when the loop quits. Wasm: it registers the callbacks and returns at once: confirmed.
- Browser: a thin wrapper over the emscripten callback. Other platforms: own implementation (may use libraries), same API, about the same behavior: confirmed. These differences live here.
- Desktop, unlike wasm: one io thread does async io. The exception to the thread ban is in docs/constraints.md. The main target is wasm32 without SharedArrayBuffer, so every feature must work without that thread: confirmed.
- The API follows the browser JavaScript event loop, so one short "JS to arf" list serves any LLM. JS promises are not copied: confirmed.
- post, post_delayed, post_repeated, post_frame: every one callable and cancellable from any thread: confirmed.
- Two schedules, `frame` (once per rendered frame, real dt) and `fixed` (steps of 1/60 s by default). Their stages share one number space; the game sets the order: confirmed.
- `alpha()` is the interpolation factor for rendering. Transforms are interpolated by module scene, not by each game: confirmed.
- Coroutines: Task<T> template (T may be void), lazy start, [[nodiscard]]: confirmed.
- The set of awaiters is open: a game adds its own without changing the engine: confirmed.
- Analogs of Promise.all, allSettled, any, race: confirmed.
- A discarded (destroyed while suspended) coroutine causes no UB and no leak: confirmed.
- Time values are `Duration` from common (int64 nanoseconds): confirmed.
- A fake loop for tests with a manual step() and the fake clock: confirmed.

## Purpose
The main event loop, frame and fixed schedules, timers, coroutines and the io thread of the desktop, one API for all platforms.
It is NOT window or input (platform, input), NOT file reading (vfs) and NOT time (clock).

## Public API
Headers: not written yet (interface-first, later topic).
- Free functions in `arf::eventloop` (ADR-007). Callbacks are `move_only_function<void()>` (common); schedule callbacks take a `Duration` argument (see below).
- `stage_t` is an alias of `uint8_t` (name: default), in namespace `arf::eventloop::stage`, which holds the engine's stages: `input` 32, `update` 64, `physics` 64, `render` 96 (values: default). A game adds its own as a `constexpr stage_t`. Both schedules use the same stage numbers.
- `on_frame(stage, fn)`: fn runs once per rendered frame; `Duration` is the real time since the last frame.
- `on_fixed(stage, step, fn)`: fn runs once per fixed step; `Duration` is the step length.
- `on_frame` and `on_fixed` return `Handle<TimerTag>`. `alpha()`: fraction in [0, 1) of the time after the last fixed step (name: default).
- `run()`: no arguments. The game registers schedules and starts coroutines before it; more may be added later, on the loop thread.
- `post(fn)`, `post_delayed(duration, fn)`, `post_repeated(duration, fn)`, `post_frame(fn)`: each returns `Handle<TimerTag>`; `cancel(handle)` returns bool for these and for `on_frame` and `on_fixed` (B7).
- `Task<T>`; `spawn(task)` hands it to the loop. Awaiters `delay(duration)`, `next_frame()`, an io result; combinators `all`, `race`, `any` (names: default). A helper resumes a coroutine on the loop thread, so a game awaiter needs only its subscription code.
- A hook run at the start of every loop turn; platform pumps window events with it (name: default).

## Consumer summary
For agents of other modules that schedule work or await in this loop. Facts only; the rules below state them.
- Register per-frame code with `on_frame(stage, fn)` and per-step code with `on_fixed(stage, step, fn)`. Both return a `Handle<TimerTag>` (Public API).
- `alpha()` is valid for rendering: it is the value after the fixed steps already run in the current frame (B20).
- `post`, `post_delayed`, `post_repeated`, `post_frame` and `cancel` may be called from any thread (Threading model).
  `cancel` returns false for a stale handle; that is not a violation (B7).
- Callbacks and coroutine continuations run on the loop thread, including io completions (B1).
- A `Task<T>` does not run until awaited or spawned (B6). Destroying a suspended Task frees it without running its code (B8).
- `all`, `race`, `any` finish the other tasks as described in B10–B12. Every awaiter cancels its subscription when destroyed (B9).
- On wasm `run()` returns at once: keep game state in objects that outlive `main()` (B13).

## Threading model
- wasm: one thread; the loop runs on the emscripten callback.
- desktop: the main thread runs the loop; the io thread posts its completions back with `post`.
- `post`, `post_delayed`, `post_repeated`, `post_frame` and `cancel`: any thread. Everything else, including `on_frame`, `on_fixed` and `alpha()`: the loop thread.

## Behavior rules
- B1: A callback or coroutine continuation runs on the loop thread, on every platform, including the completion of an async io operation (confirmed).
- B2: Callbacks given to `post` run in the order of posting (confirmed).
- B3: A `post_delayed` callback runs no earlier than its delay on the clock module's time. With the fake clock a test advances time and the timers fire (confirmed).
- B4: A `post_repeated` callback repeats until cancelled (confirmed).
- B5: A `post_frame` callback runs once, before the first stage of the next frame (confirmed).
- B6: A Task does not run until it is awaited or spawned (confirmed).
- B7: `cancel` returns true if the callback will never run, false if it is running, has run or the handle is stale (not a violation). A running callback is not interrupted. A cancel inside its own `post_repeated` or schedule callback stops further runs (confirmed).
- B8: Destroying a suspended Task frees its frame, runs destructors of its locals, runs none of its code and cancels what it waited for. Pending Tasks are destroyed the same way at shutdown (confirmed).
- B9: Every awaiter cancels its subscription in its destructor, game awaiters too (confirmed).
- B10: `all` returns the results of all tasks; `allSettled` is the same function (confirmed).
- B11: `race` returns the result of the first finished task; the others are destroyed (B8) (confirmed).
- B12: `any` takes Tasks of `expected<T, E>`: the first success, or all errors if none; the rest are destroyed (confirmed).
- B13: On wasm run() returns at once, so objects on the stack of main() are destroyed while the loop goes on; the game keeps its state in objects that outlive main() (confirmed; verify with emcc).
- B14: Inside one schedule, functions run in the order of their stage number; equal numbers run in registration order (suggested).
- B15: A fixed function runs once per step of its registered length; a step runs only when the accumulator holds a full step (suggested).
- B16: `alpha()` is in [0, 1): the time accumulated after the last step, divided by the step length (suggested).
- B17: Registering or cancelling a schedule function inside a running frame takes effect from the next frame (suggested).
- B18: `next_frame()` resumes its coroutine in the next frame, in the stage where it suspended (suggested).
- B19: A fixed stage runs its steps at the place of its number among the frame stages of the same frame (suggested).
- B20: `alpha()` read in a frame stage is the value after the fixed steps already run in that frame (suggested).

## Design rules
- Web: no own loop logic, only the emscripten callback. Desktop: own loop and one io thread.
- A Task owns its coroutine frame and destroys it if the coroutine did not finish.
- `unhandled_exception` of the promise: not decided. With -fno-exceptions (ADR-009) the compiler may still require it; verify when the header is written.

## User messages
None.

## Test strategy
Tests use doctest (ADR-010). Behavior is checked with the fake loop and the fake clock.
Open checks not yet covered by a test or a build:
- Native gcc 14 and clang 19 build and run the coroutine code (Task, awaiters).
- Destroying a suspended Task (B8) does not leak and does not run its code; test with ASan.
- Coroutine code adds a measurable size to the wasm build; measure against docs/constraints.md.
- A mobile browser runs the wasm build with coroutines.
- Clang -O2 coroutine miscompile reported upstream (llvm#236815, unverified): check with the pinned compiler.

## Decisions
Global ADR-007, ADR-009, ADR-010. No module-specific ADRs.

