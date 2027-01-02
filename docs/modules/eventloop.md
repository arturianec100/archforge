# Module: eventloop

Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- The game never writes the loop: it registers frame stage functions and fixed step functions, and the loop calls them: confirmed.
- run() is called from main() of an executable, never from a library. Desktop: it holds the loop and returns when the loop quits. Wasm: it registers callbacks and returns at once: confirmed.
- Browser: a thin wrapper over the emscripten callback. Other platforms: own implementation, same API and about the same behavior: confirmed.
- Desktop only: one io thread does async io. The main target is wasm32 without threads, so every feature works without that thread: confirmed.
- The API follows the browser event loop model; JS promises are not copied: confirmed.
- post, post_delayed, post_repeated, post_frame: callable and cancellable from any thread: confirmed.
- Frame stages run once per rendered frame; stages share one number space and the game sets the order: confirmed.
- Engine frame stages have fixed numbers: input 32, update 64, physics 64, flush 80, effects 88, render 96 (confirmed 2026-12-19).
- Each timer, frame stage, fixed schedule and awaiter is bound to a `Clock&` (clock module). The default is the simulation clock. Frame stages on a stopped clock run with `dt = 0`: confirmed.
- Awaiters that wait on time or on a frame take the `Clock&`: `delay(Clock&, ...)` and `next_frame(Clock&)`. The awaiter stores the clock and is registered on it: confirmed.
- One fixed step length for the engine, default 1/60 s from project config, changeable at runtime: confirmed.
- Fixed steps have one accumulator per clock. `alpha(clock)` is relative to the fixed step: confirmed.
- Fixed steps are not ordered against frame stages: confirmed.
- Coroutines: Task<T> (T may be void), lazy start, [[nodiscard]]: confirmed.
- The set of awaiters is open: a game adds its own without changing the engine: confirmed.
- Analogs of Promise.all, any, race: confirmed.
- A destroyed suspended coroutine causes no UB and no leak: confirmed.
- Fake loop and fake io for tests, driven by `turn(real_dt)`: confirmed.
- Async io is an awaitable over a clean `run_io` call: confirmed.
- All free functions of this module live in `arf::eventloop` (module decision): confirmed.
- The loop computes the real dt of each turn from `clock::monotonic_now()` and passes it to `advance` (changed, confirmed).
- A long pause must not make the fixed schedule run thousands of steps: the real dt is clamped by `max_frame_dt` (confirmed in chat, value default 250 ms).
- Hooks that run at the start of every turn: `on_turn_begin`. Platform uses it on desktop to pump SDL events; web uses none (Q-015, closed: option B): confirmed (2026-12-09).

## Purpose
The main loop, frame stages, fixed steps, timers, coroutines, turn hooks and desktop io, with one API for all platforms.
It is NOT window or input (platform, input), NOT the clocks themselves (clock), NOT file reading (vfs).

## Public API
Headers are not written yet (interface-first, later topic).
- Free functions in `arf::eventloop`. Callbacks are `move_only_function<void()>` (common); frame stage callbacks take `duration dt`.
- Every function that takes a clock has an overload without it, which uses `simulation_clock()`.
- `stage_t` is an alias of `uint8_t` in `arf::eventloop::stage`. Engine stages: `input` 32, `update` 64, `physics` 64, `flush` 80 (structural changes of ecs and other owners), `effects` 88 (observables flush, then gui sampled bindings), `render` 96. A game adds its own stages, with numbers of its choice.
- `on_frame(Clock&, stage_t, fn)`: `fn(dt)` runs once per rendered frame, with `dt` equal to the clock's `dt()` of that frame. Returns `Handle<TimerTag>`.
- `on_fixed(Clock&, fn)`: `fn()` runs once per fixed step of that clock. Returns `Handle<TimerTag>`.
- `on_turn_begin(fn)`: `fn()` runs at the start of every turn, before any clock advances. Returns `Handle<TimerTag>`.
- `fixed_step()` and `set_fixed_step(duration)`: one engine-wide step.
- `alpha(Clock&)`: the fraction in [0, 1) of time since the last fixed step of that clock, divided by `fixed_step()`.
- `step_count(Clock&)`: the number of fixed steps that clock has run since it was created. It counts steps whether or not on_fixed functions exist (B32).
- `post(fn)`, `post_frame(fn)`: no clock. `post_delayed(Clock&, duration, fn)` and `post_repeated(Clock&, duration, fn)`: time counted on the given clock. Each returns `Handle<TimerTag>`.
- `cancel(handle)`: returns bool for all handles above.
- `Task<T>`: move-only, [[nodiscard]], lazy. `spawn(Task<void>)` hands it to the loop from any thread. A Task has no clock of its own; the awaiters it waits on carry one.
- Awaitables: `delay(Clock&, duration)`, `next_frame(Clock&)`, and `next_frame()` (on the simulation clock), `run_io(work)` (`work` is `move_only_function<T()>`).
- Combinators over vectors: `all`, `race`, `any`.
- `run()`, `quit()`.
- Test only, `tests/eventloop_fake.h`: `FakeLoop` with `turn(duration real_dt)`, which runs one turn with the given real dt. `FakeLoop` owns a `FakeIo`: the `run_io` work queued before a turn runs inside that turn, on the loop thread.

## Consumer summary
For agents of other modules that schedule work or await in this loop.
- Register per-frame code with `on_frame(clock, stage, fn)` and per-step code with `on_fixed(clock, fn)`; both return a handle (Public API).
- Engine stages: `flush` (80) for structure changes that must land before the rest of the frame, `effects` (88) for work that reads this frame's structure and must finish before render (Public API).
- Register code that must run at the start of every turn with `on_turn_begin(fn)` (B31).
- Use `simulation_clock()` for gameplay, `presentation_clock()` for UI. A stopped simulation clock runs its frame stages with `dt = 0` (B26).
- Awaiters `delay(clock, ...)` and `next_frame(clock)` take the clock they wait on; destroying that clock destroys the Tasks waiting on it (B28).
- `alpha(clock)` is valid for rendering (B16, B20).
- `step_count(clock)` tells a caller whether a new fixed step ran since it last looked (B32).
- `post`, `post_delayed`, `post_repeated`, `post_frame`, `cancel`, `spawn` and `run_io` may be called from any thread (B22).
- Callbacks and coroutine continuations run on the loop thread (B1).
- A `Task<T>` does not run until awaited or spawned (B6). Destroying a suspended Task frees it without running its code (B8), on the loop thread (B23).

## Threading model
- wasm: one thread; the loop runs on the emscripten callback.
- desktop: the main thread runs the loop; the io thread posts completions back with `post`.
- Any thread: `post`, `post_delayed`, `post_repeated`, `post_frame`, `cancel`, `spawn`, `run_io` (the call itself).
- Loop thread only: `on_frame`, `on_fixed`, `on_turn_begin`, `alpha`, `set_fixed_step`, `delay`, `next_frame`, the other awaiters, resuming a coroutine, destroying a suspended Task, unsubscribing an awaiter.

## Behavior rules
- B1: A callback or continuation runs on its executor, the loop thread by default, including io completions (confirmed).
- B2: Callbacks given to `post` run in the order of posting (confirmed).
- B3: A `post_delayed` callback runs when its clock has advanced by at least the delay. With a stopped clock it does not run (confirmed).
- B4: A `post_repeated` callback repeats until cancelled, counted on its clock (confirmed).
- B5: A `post_frame` callback runs once, before the first stage of the next frame (confirmed).
- B6: A Task does not run until awaited or spawned (confirmed).
- B7: `cancel` returns true if the callback will never run, false if it is running, has run, or the handle is stale (confirmed).
- B8: Destroying a suspended Task frees its frame, runs destructors of its locals, runs none of its code, and cancels what it waited for (confirmed).
- B9: Every awaiter cancels its subscription in its destructor (confirmed).
- B10: `all` returns the results of all tasks (confirmed).
- B11: `race` returns the first finished result; the others are destroyed (B8) (confirmed).
- B12: `any` takes Tasks of `expected<T, E>`: the first success, or all errors if none (confirmed).
- B13: On wasm run() returns at once; the game keeps state in objects that outlive main() (confirmed).
- B14: Inside one frame, stage functions run in the order of their stage number; equal numbers run in registration order (confirmed).
- B15: Each clock with fixed schedules has one accumulator, fed by the clock's `dt()`. Each full fixed step calls that clock's `on_fixed` functions once (confirmed).
- B16: `alpha(clock)` is in [0, 1): the accumulated time since the last fixed step, divided by `fixed_step()`. A late step makes it larger, so it is clamped below 1 (confirmed).
- B17: Registering or cancelling a schedule inside a running frame takes effect from the next frame (confirmed).
- B18: `next_frame(clock)` resumes in the next frame of that clock, in the stage where it suspended (confirmed).
- B19: removed.
- B20: `alpha(clock)` read in a frame stage is the value at the moment of the read (confirmed).
- B21: `quit()` makes run() return at the end of the current turn on desktop; on wasm the callbacks stop (confirmed).
- B22: `spawn` and `run_io` from any thread take effect at the start of the next turn (confirmed).
- B23: Destroying a suspended Task and unsubscribing an awaiter run only on the loop thread (confirmed).
- B24: An awaiter resumes its coroutine on the executor it was created with (confirmed).
- B25: `set_fixed_step(d)` takes effect at the start of the next turn; `alpha` uses the step in effect (confirmed).
- B26: A frame stage on a stopped clock runs with `dt = 0`, and its `on_fixed` schedules do not run (confirmed).
- B27: `set_fixed_step(d)` with `d <= 0` is a caller violation: `ARF_CHECK` logs, the step does not change (confirmed).
- B28: Destroying a clock cancels every timer, schedule and schedule-bound awaiter registered on it, and destroys every suspended Task waiting on it as in B8 (default, kept).
- B29: `fixed_step()` is 1/60 s without a value in the project config; otherwise read from config at startup (confirmed).
- B30: The real dt of a turn is clamped to `max_frame_dt` before it reaches any clock. The key `max_frame_dt` is read from project config; without it the value is 250 ms (default, chosen in chat).
- B31: `on_turn_begin` callbacks run at the start of each turn, before any clock advances, in registration order (confirmed).
- B32: `step_count(clock)` increases by one for each fixed step the clock runs, and does not change while the clock is stopped (default).

## Design rules
- Web: no own loop logic, only the emscripten callback. Desktop: own loop and one io thread.
- Each turn runs the `on_turn_begin` callbacks (B31), computes the real dt from `clock::monotonic_now()`, clamps it (B30), and calls `advance` on the real clock, then on the clocks that schedules use.
- Desktop: platform registers an `on_turn_begin` callback at startup that pumps SDL events. Web registers none (Q-015 closed, option B). The loop itself makes no pump call.
- The loop calls `advance` on each clock once per turn; the clock applies its own scale (clock module).
- A Task owns its coroutine frame and destroys it if the coroutine did not finish.
- Every awaiter stores its executor and its clock at creation (B24). A clock keeps the list of awaiters registered on it, so destroying the clock can find them (B28).
- The first game has one executor, the loop.
- io on wasm has no thread: `run_io` runs its work on the loop thread at the next turn.
- The coroutine promise's `unhandled_exception()` logs and calls `std::terminate()`; unreachable with -fno-exceptions (default; verify).
- Engine code never calls `arf::eventloop::detail::*`.

## User messages
None.

## Test strategy
Tests use doctest (ADR-010), in tests/eventloop_test.cpp, with `FakeLoop` and its `FakeIo`. The test calls `turn(real_dt)` with explicit dt values; it never calls `run()` and never reads a clock.
Checks: B3 (delayed fires after the clock advances; not while stopped); B15 (number of `on_fixed` calls equals advanced time divided by the step); B16 and B20 (alpha values); B18 (`next_frame(clock)` resumes in the next frame of that clock); B25, B26, B27 (step change, stopped clock, rejected step); B28 (destroying a clock cancels its timers and destroys its waiting Tasks); B30 (a turn with dt above `max_frame_dt` advances clocks by the clamped value); B31 (`on_turn_begin` callbacks run before the clocks advance, in order); `run_io` work completes in the turn that `FakeIo` runs it; B14 with the engine stage numbers (flush before effects before render); B21 on desktop build only.
Also B32: step_count rises by one per fixed step and stays still on a stopped clock.

Open checks: gcc 14 and clang 19 build the coroutine code; destroying a suspended Task leaks nothing (ASan); `unhandled_exception()` compiles with -fno-exceptions on gcc, clang and emcc; coroutine size in the wasm build against constraints.md.
Open checks: gcc 14 and clang 19 build the coroutine code; destroying a suspended Task leaks nothing (ASan); `unhandled_exception()` compiles with -fno-exceptions on gcc, clang and emcc; coroutine size in the wasm build against constraints.md.

## Decisions
Global ADR-007, ADR-009, ADR-010, ADR-013 (Q-015 closed, option B). Clock rules are in modules/clock.md. No module-specific ADRs.
