# Module: clock

Max 150 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Two kinds of time: monotonic for dt and timers, wall for dates and saves: confirmed.
- `monotonic_now()` is a free function in `arf::clock`, from a fixed start point of the process. It is read by eventloop to compute the real dt; clocks do not read it themselves (changed, confirmed).
- No fake time source. Tests pass the dt to `advance` directly (changed, confirmed).
- `time_now()` returns `arf::time_point` in UTC. It is a free function in `arf::clock`: confirmed.
- `duration` is the one time-span type of all modules, in `arf` (ADR-006): confirmed.
- `time_point` is an alias of `std::chrono::system_clock::time_point`: confirmed.
- `Clock` is a class in `arf`, not in `arf::clock`. It is the one exception to ADR-006, because its owner is clear from its name: confirmed (2026-12-09).
- `Clock` is a class with a parent, a scale and its own dt. The root clock is the real time: confirmed.
- Each clock is created with a flag `follows_pause`. The simulation clock has it set; the presentation clock and the root do not (changed, confirmed).
- Scale is `float`, default 1.0, set per clock with `set_scale`, which works on every clock. Negative or NaN is rejected: confirmed (changed).
- Effective scale = set scale, multiplied by 0 when `follows_pause` is set and the mask stops the simulation, otherwise by 1 (changed, confirmed).
- Clocks are objects passed by reference, never enum values: confirmed.
- Pause is one bit mask of `PauseReason`, shared by local and network reasons. A reason is set and cleared only by its owner: confirmed.
- The mask has eight reasons, one bit each: `UserMenu` (bit 0), `ExternalAdBreak` (bit 1), `PlatformBackground` (bit 2), `RenderContextLost` (bit 3), `RenderContextRestoring` (bit 4), `AuthoritativeMatchPause` (bit 5), `AssetLoading` (bit 6), `EditorSingleStep` (bit 7): confirmed (names chosen by the human).
- All eight bits stop the simulation. Which bits stop it is one table in one place: confirmed.
- Subscribers receive every change of the mask. What each subsystem does (audio, render, input, net, save) is decided by its own module, not here: confirmed.

## Purpose
Clocks (real, simulation, presentation), their scale, the pause mask and its subscribers, the monotonic reading, the time-span type `duration`, and the wall time alias `time_point`.
It is NOT the event loop and its timers (eventloop), NOT the reaction of audio, render, input, net or save to pause (their modules), and NOT sleep.

## Public API
Headers engine/clock/clock.h, engine/clock/duration.h, engine/clock/pause.h, with .cpp files.
- `duration` (in `arf`): int64 nanoseconds. `time_point` (in `arf`): alias of `std::chrono::system_clock::time_point`.
- `monotonic_now()` and `time_now()`: free functions in `arf::clock` (ADR-007).
- `Clock` (in `arf`): non-copyable, non-movable. Created with a reference to its parent and the flag `follows_pause`, or as the root.
  - `scale()` and `set_scale(float)`: the set scale, not the effective one.
  - `dt()`: the scaled delta of the last advance. `now()`: the scaled total since the clock's start.
  - `advance(duration real_dt)`: called by eventloop once per turn with the real dt. Scales it and keeps the fractional remainder.
- `real_clock()`: the root. `simulation_clock()`: child of the root with `follows_pause` set. `presentation_clock()`: child of the root without it. These are free functions in `arf::clock` and return `Clock&`.
- `enum class PauseReason` with `underlying_type` `std::uint32_t`, eight enumerators with the values in Requirements. The mask type is `std::underlying_type_t<PauseReason>`.
- `pause_set(PauseReason, bool)`, `pause_mask()`: free functions in `arf::clock`.
- `subscribe_pause(fn(PauseMask old, PauseMask now))` returns `Handle<PauseSubscriptionTag>`; `unsubscribe_pause(handle)`. `PauseSubscriptionTag` is declared here, because these functions take and return its handle.

## Consumer summary
For agents of other modules that read time, pause, or take a clock.
- `duration` is the one time-span type; int64 nanoseconds (B12).
- `monotonic_now()` is the reading for measuring elapsed time from any thread (B2, B3).
- `real_clock()`, `simulation_clock()`, `presentation_clock()` are the clocks a caller can use. Use `simulation_clock()` for gameplay and physics, `presentation_clock()` for UI and effects, `real_clock()` for measurements that must not stop (B1, B9).
- A clock's `dt()` is the scaled delta of the last advance and is zero while its effective scale is zero (B4, B16).
- `set_scale` changes the set scale of any clock; the pause mask can still stop a simulation clock (B16).
- `pause_set` takes a reason and a value; a set reason stays set until the same reason is cleared by the same owner (B7).
- Any pause reason stops the simulation clocks (B8). Whether audio, render, input or net react to a reason is decided by those modules.
- Subscribers run on the loop thread after a change of the mask (B10).
- A child clock must not outlive its parent (B11).
- Threading: `pause_set`, `advance` and `set_scale` are loop thread only. `monotonic_now()` and `time_now()` are any thread.

## Threading model
`monotonic_now()` and `time_now()` may be called from any thread. Clocks, the pause mask and subscriptions are loop thread only.

## Behavior rules
- B1: The root clock advances by the real dt passed to `advance` (changed, confirmed).
- B2: `monotonic_now()` never goes backward (confirmed; spike: 0 backward steps in 1,000,000 calls on desktop and browser).
- B3: `monotonic_now()` counts from a fixed point when the module first loads (default).
- B4: A clock whose effective scale is 0 has `dt() == 0`; its `now()` does not move (confirmed).
- B5: `set_scale(v)` with `v < 0` or NaN is a caller violation: `ARF_CHECK` logs, the scale stays unchanged (default).
- B6: A scale change or mask change takes effect at the next `advance` (default; same rule as eventloop B25).
- B7: `pause_set(r, true)` twice has the same effect as once; `pause_set(r, false)` clears only bit `r` (confirmed).
- B8: A clock with `follows_pause` has effective scale 0 when the mask has any bit set, and its set scale otherwise (changed, confirmed). Every current reason sets this; a later reason that must not stop the simulation needs its row in the table (Design rules).
- B9: A clock without `follows_pause` ignores the mask: its effective scale is its set scale (changed, confirmed).
- B10: Each change of the mask calls every subscriber once with the old and new mask, in registration order (default).
- B11: A child clock must not outlive its parent; the violation is checked with `ARF_CHECK` at child destruction (default).
- B12: `duration` holds int64 nanoseconds; its range is about 292 years in each direction (confirmed).
- B13: The scaled delta is rounded to whole nanoseconds, and the fractional remainder is carried to the next advance in `double` (default; see Design rules).
- B14: `time_now()` returns UTC; no local time zone is applied (confirmed).
- B15: removed (no fake monotonic source; tests pass dt to `advance`).
- B16: Effective scale = set scale × (0 if `follows_pause` and the mask stops the simulation, else 1) (changed, confirmed).

## Design rules
- The remainder of B13 is kept as `double` nanoseconds in [0, 1) inside `Clock`. A `float` scale is multiplied in `double`.
- Enumerators of PauseReason are single bits, written as `1 << n` for n in 0 to 7 (default). Masks are combined with `std::underlying_type_t`, not with literal integers.
- The stopping table is one `constexpr` array in `pause.cpp`, indexed by the bit number of `PauseReason`, with one row per reason. All eight rows say "stops" today. Adding a reason means one row there.
- `pause.cpp` owns the mask as process-wide state, behind free functions (ADR-007). `Clock` itself is a class.
- `monotonic_now()` reads std::chrono::steady_clock, and `time_now()` reads std::chrono::system_clock, only.
- Handles are `Handle<Tag>` from common (ADR-012).
- Sums and differences of `duration` values use the `duration` type; no conversion to floating point except the scale multiply.

## User messages
None.

## Test strategy
Tests use doctest (ADR-010), in tests/clock_test.cpp. No fake source: each test passes the dt to `advance`.
- A child with set scale 0.5 advances half of the parent, and the remainder is carried across ten advances of 1/3 ns (B13).
- The stopping table: each reason alone stops a `follows_pause` clock, and an empty mask leaves it running. A clock without `follows_pause` keeps its scale in every case (B8, B9).
- `set_scale` on the simulation clock while paused: `dt()` stays 0 until the pause is cleared, then the set scale applies (B16).
- Subscribers receive old and new masks in order; a repeated `pause_set(r, true)` notifies once (B7, B10).
- Negative and NaN scale are rejected and leave the value unchanged (B5).
- `monotonic_now()` does not decrease over 1000 consecutive calls (B2).
- `duration` size and period checked with static_assert (B12); `time_now()` return type is `arf::time_point` (B14).
- Enumerator values are checked with static_assert: each is a single bit and all eight are distinct.
No fakes are needed.

## Decisions
Global ADR-006, ADR-007, ADR-010, ADR-012. No module-specific ADRs.
