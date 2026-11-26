# Module: clock

Max 120 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- Two clocks: monotonic for dt and timers, wall for dates and saves: confirmed.
- `monotonic_now()` returns `duration` from a fixed start point of the process: confirmed.
- `time_now()` returns `arf::time_point` in UTC. The two types are never mixed: confirmed.
- `duration` is the one time-span type of all modules, in `arf` (ADR-006): confirmed. It lives in this module, because it is the clock's time type.
- `time_point` is an alias in `arf` of `std::chrono::system_clock::time_point`: confirmed (requested by the human).
- No time scaling, no sleep, no timers in this module: confirmed.
- Tests replace both clocks with fakes: confirmed.
- Relies on std::chrono, which works on desktop and emscripten (spikes of 2026-11-26): confirmed.
- Local time zone is not provided; the first game does not need it: confirmed.

## Purpose
The two time sources of the engine, the time-span type `duration`, the wall time alias `time_point`, and a fake for tests.
It is NOT the event loop and its timers (eventloop), NOT game time or pause (scene, eventloop), and NOT sleep.

## Public API
Headers engine/clock/clock.h and engine/clock/duration.h, with clock.cpp.
- `duration` (in `arf`): alias of `std::chrono::duration<int64_t, std::nano>`, the one time-span type of all module APIs.
- `time_point` (in `arf`): alias of `std::chrono::system_clock::time_point`, the wall time type of this module.
- Free functions in `arf::clock` (ADR-007): `monotonic_now()` returns `arf::duration`; `time_now()` returns `arf::time_point`.
- `FakeClock`: a class holding a monotonic value and a wall value; `set(...)` sets both, `advance(duration)` moves the monotonic value forward.
- `set_fake(FakeClock*)`: makes both functions read the fake; `set_fake(nullptr)` restores the real clocks.

## Consumer summary
For agents of other modules that read time or take time spans. Facts only; the rules below state them.
- `duration` is the one time-span type. It holds int64 nanoseconds (B7).
- A chrono duration that converts without loss converts to `duration` implicitly; a floating-point one needs an explicit cast (B8).
- `monotonic_now()` gives time from a fixed start point for dt and timers (B1, B2).
- `time_now()` gives UTC wall time as `arf::time_point`, for dates and saves. Do not use it for dt (B3, B9).
- In tests, `set_fake` replaces both clocks; the test restores the real ones at its end (B4, B5, B6).
- Threading: both functions may be called from any thread (Threading model).

## Threading model
Both functions may be called from any thread. `set_fake` and `FakeClock` are for the test thread only; no other thread reads the clock while a test changes it (default).

## Behavior rules
- B1: `monotonic_now()` never goes backward on the real clock (confirmed; spike: 0 backward steps in 1,000,000 calls on desktop and browser).
- B2: The start point of `monotonic_now()` is fixed when the module first loads (default).
- B3: `time_now()` gives UTC; no local time zone is applied (confirmed).
- B4: With a fake set, `monotonic_now()` returns exactly the fake's monotonic value, and `time_now()` its wall value (confirmed).
- B5: `advance` adds to the monotonic value and does not change the wall value (confirmed).
- B6: `set_fake(nullptr)` restores the real clocks for both functions (confirmed).
- B7: `duration` holds int64 nanoseconds; its range is about 292 years in each direction (confirmed; moved from module type).
- B8: A chrono duration that converts without loss (for example 1000ms) converts to `duration` implicitly; a floating-point duration needs an explicit cast (confirmed; moved from common).
- B9: `time_point` is exactly `std::chrono::system_clock::time_point`, and `time_now()` returns that type (confirmed).

## Design rules
- Two free functions are the whole public surface of the clock; the fake is a class passed by pointer to the setter (ADR-007).
- The real clock uses std::chrono::steady_clock and std::chrono::system_clock only.
- `duration` and `time_point` are using-declarations in their header, with no logic. `duration` uses int64_t from common/types.h.

## User messages
None.

## Test strategy
Tests use doctest (ADR-010), in tests/clock_test.cpp. Checks: B4 and B5 with a fake; B6 that the real clock is restored; B1 on the real clock over 1000 consecutive calls (no step backward); B7 the representation is int64_t and the period is nano (static_assert); B8 a milliseconds value converts implicitly and a floating-point duration does not (`std::is_convertible_v` is false); B9 `std::is_same_v<arf::time_point, std::chrono::system_clock::time_point>` and the return type of `time_now()`. Each test that sets a fake restores the real clock at its end.

## Decisions
Global ADR-006, ADR-007, ADR-010. No module-specific ADRs.
