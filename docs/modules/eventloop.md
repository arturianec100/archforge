# Module: eventloop

Max 120 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- The game never writes the loop: it registers frame stage functions (`on_frame`) and fixed step functions (`on_fixed`), and the loop calls them: confirmed.
- run() is called from main() of an executable, never from a library. Desktop: it holds the `while` and returns when the loop quits. Wasm: it registers the callbacks and returns at once: confirmed.
- Browser: a thin wrapper over the emscripten callback. Other platforms: own implementation (may use libraries), same API, about the same behavior: confirmed. These differences live here.
- Desktop, unlike wasm: one io thread does async io. The exception to the thread ban is in docs/constraints.md. The main target is wasm32 without SharedArrayBuffer, so every feature must work without that thread: confirmed.
- The API follows the browser JavaScript event loop, so one short "JS to arf" list serves any LLM. JS promises are not copied: confirmed.
- post, post_delayed, post_repeated, post_frame: every one callable and cancellable from any thread: confirmed.
- Frame stages run once per rendered frame with real dt; their stages share one number space, and the game sets the order: confirmed.
- Fixed steps run through post_repeated with the step as period, so they are not ordered against frame stages (changed from the first version; the human accepted this, see B15).
- `alpha()` is the interpolation factor for rendering. Transforms are interpolated by module scene, not by each game: confirmed.
- Coroutines: Task<T> template (T may be void), lazy start, [[nodiscard]]: confirmed.
- The set of awaiters is open: a game adds its own without changing the engine: confirmed.
- Analogs of Promise.all, allSettled, any, race: confirmed.
- A discarded (destroyed while suspended) coroutine causes no UB and no leak: confirmed.
- Time values are `duration` from module clock, int64 nanoseconds: confirmed.
- A fake loop for tests with a manual step() and the fake clock: confirmed.
- Async io is an awaitable over a clean `run_io` call; a later vfs module builds specialized awaiters on it: confirmed.
- Future parallel ECS systems may run coroutines on a thread pool: the design keeps room for it, the first game is single-threaded: confirmed.
- All free functions of this module live in `arf::eventloop`, even where ADR-006 would put a type-like name elsewhere: confirmed (module decision by the human).

## Purpose
The main event loop, frame and fixed schedules, timers, coroutines and the io thread of the desktop, one API for all platforms.
It is NOT window or input (platform, input), NOT file reading (vfs) and NOT time (clock).

## Public API
Headers: not written yet (interface-first, later topic).
- Free functions in `arf::eventloop` (ADR-007). Callbacks are `move_only_function<void()>` (common); schedule callbacks take a `duration` argument (see below).
- `stage_t` is an alias of `uint8_t` (name: default), in namespace `arf::eventloop::stage`, which holds the engine's stages: `input` 32, `update` 64, `physics` 64, `render` 96 (values: default). A game adds its own as a `constexpr stage_t`.
- `on_frame(stage, fn)`: fn runs once per rendered frame; `duration` is the real time since the last frame. Returns `Handle<TimerTag>`.
- `on_fixed(step, fn)`: fn runs once per fixed step of length `step` (default 1/60 s). Implemented through `post_repeated`. Returns `Handle<TimerTag>`.
- `alpha()`: fraction in [0, 1) of the time since the last step of the default fixed schedule, divided by its length (name: default).
- `run()`: no arguments. The game registers schedules and starts coroutines before it; more may be added later, on the loop thread.
- `post(fn)`, `post_delayed(duration, fn)`, `post_repeated(duration, fn)`, `post_frame(fn)`: each returns `Handle<TimerTag>`; `cancel(handle)` returns bool for these and for `on_frame` and `on_fixed` (B7).
- `Task<T>`; `spawn(task)` hands it to the loop (any thread, B22). Awaiters `delay(duration)`, `next_frame()`, `run_io(work)`; combinators `all`, `race`, `any` (names: default). A helper resumes a coroutine on its executor, so a game awaiter needs only its subscription code.
- `run_io(work)`: an awaitable that runs `work` on the io thread (desktop) and resumes the coroutine on the loop thread with its result (name: default). On wasm `work` runs on the loop thread in the next loop turn, through `post`; the API is the same, but a blocking `work` stalls the game there.
- A hook run at the start of every loop turn; platform pumps window events with it (name: default).

## Consumer summary
For agents of other modules that schedule work or await in this loop. Facts only; the rules below state them.
- Register per-frame code with `on_frame(stage, fn)` and per-step code with `on_fixed(step, fn)`. Both return a `Handle<TimerTag>` (Public API).
- `alpha()` is valid for rendering: it is the fraction of the time since the last fixed step (B16, B20).
- `post`, `post_delayed`, `post_repeated`, `post_frame`, `cancel`, `spawn` and `run_io` may be called from any thread (Threading model, B22).
  `cancel` returns false for a stale handle; that is not a violation (B7).
- Callbacks and coroutine continuations run on the loop thread, including io completions (B1).
- A `Task<T>` does not run until awaited or spawned (B6). Destroying a suspended Task frees it without running its code (B8), and only on the loop thread (B23).
- `all`, `race`, `any` finish the other tasks as described in B10–B12. Every awaiter cancels its subscription when destroyed, on the loop thread (B9, B23).
- On wasm `run()` returns at once: keep game state in objects that outlive `main()` (B13).

## Threading model
- wasm: one thread; the loop runs on the emscripten callback.
- desktop: the main thread runs the loop; the io thread posts its completions back with `post`.
- Any thread: `post`, `post_delayed`, `post_repeated`, `post_frame`, `cancel`, `spawn`, `run_io` (the call itself).
- Loop thread only: `on_frame`, `on_fixed`, `alpha()`, `delay`, `next_frame`, the other awaiters, resuming a coroutine, destroying a suspended Task, unsubscribing an awaiter.
- Future: a coroutine may resume on a pool executor (Design rules). This is not used in the first game.

## Behavior rules
- B1: A callback or coroutine continuation runs on its executor, which is the loop thread by default, including the completion of an io operation (confirmed).
- B2: Callbacks given to `post` run in the order of posting (confirmed).
- B3: A `post_delayed` callback runs no earlier than its delay on the clock module's time. With the fake clock a test advances time and the timers fire (confirmed).
- B4: A `post_repeated` callback repeats until cancelled (confirmed).
- B5: A `post_frame` callback runs once, before the first stage of the next frame (confirmed).
- B6: A Task does not run until it is awaited or spawned (confirmed).
- B7: `cancel` returns true if the callback will never run, false if it is running, has run or the handle is stale (not a violation). A running callback is not interrupted. A cancel inside its own `post_repeated` or schedule callback stops further runs (confirmed).
- B8: Destroying a suspended Task frees its frame, runs destructors of its locals, runs none of its code and cancels what it waited for. Pending Tasks are destroyed the same way at shutdown (confirmed).
- B9: Every awaiter cancels its subscription in its destructor, game awaiters too (confirmed).
- B10: `all` returns the results of all tasks (confirmed).
- B11: `race` returns the result of the first finished task; the others are destroyed (B8) (confirmed).
- B12: `any` takes Tasks of `expected<T, E>`: the first success, or all errors if none; the rest are destroyed (confirmed).
- B13: On wasm run() returns at once, so objects on the stack of main() are destroyed while the loop goes on; the game keeps its state in objects that outlive main() (confirmed; verify with emcc).
- B14: Inside one frame, stage functions run in the order of their stage number; equal numbers run in registration order (confirmed).
- B15: Fixed steps run through `post_repeated` with the step as period. Each run is one fixed step. They are not ordered against frame stages; the relative order of a step and a frame is whatever the timer gives (changed; accepted by the human, see Requirements).
- B16: `alpha()` is in [0, 1): the time since the last fixed step, divided by the step length. A late timer makes it larger, so it is clamped to just below 1 (confirmed).
- B17: Registering or cancelling a schedule function inside a running frame takes effect from the next frame (confirmed).
- B18: `next_frame()` resumes its coroutine in the next frame, in the stage where it suspended (confirmed).
- B19: removed (its rule belonged to the accumulator order of the earlier design; see B15).
- B20: `alpha()` read in a frame stage is the value at the moment of the read (changed; the value follows the time, not the frame) (confirmed).
- B21: `quit()` makes run() return at the end of the current loop turn on desktop. On wasm the callbacks stop being called (default; suggested, to confirm).
- B22: `spawn` and `run_io` from any thread take effect at the start of the next loop turn (default).
- B23: Destroying a suspended Task and unsubscribing an awaiter run only on the loop thread (confirmed).
- B24: An awaiter resumes its coroutine on the executor it was created with; the default is the loop thread (confirmed; Z design).

## Design rules
- Web: no own loop logic, only the emscripten callback. Desktop: own loop and one io thread.
- A Task owns its coroutine frame and destroys it if the coroutine did not finish.
- Every awaiter stores its executor at creation (B24). The first game has one executor, the loop; a pool is added later as another executor without changing the awaiter API or B1.
- io on wasm has no thread: run_io runs its work on the loop thread (see Public API).
- All free functions of this module are in `arf::eventloop`, not in `arf` (module decision; see Requirements).

## User messages
None.

## Test strategy
Tests use doctest (ADR-010). Behavior is checked with the fake loop, the fake clock and a fake io: `run_io` work is run by the fake on the loop thread at the next `step()`, so the test controls when it completes.
Open checks not yet covered by a test or a build:
- Native gcc 14 and clang 19 build and run the coroutine code (Task, awaiters).
- Destroying a suspended Task (B8) does not leak and does not run its code; test with ASan.
- With -fno-exceptions, check whether the coroutine promise still needs unhandled_exception; verify with gcc 14, clang 19 and emcc when the header is written.
- Coroutine code adds a measurable size to the wasm build; measure against docs/constraints.md.
- A mobile browser runs the wasm build with coroutines.
- Clang -O2 coroutine miscompile reported upstream (llvm#236815, unverified): check with the pinned compiler.

## Decisions
Global ADR-007, ADR-009, ADR-010. No module-specific ADRs.
