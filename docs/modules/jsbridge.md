# Module: jsbridge

Max 120 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- The name is `jsbridge` (no underscore): confirmed.
- Only this module contains `EM_ASM`, `EM_JS` and `EM_ASYNC_JS`. Other modules call typed C++ functions: confirmed.
- A JS callback only passes a message to a sink. Game code never runs inside a JS callback: confirmed.
- Desktop build: each function is a no-op that returns its documented value: confirmed.
- embind (`emscripten::val`) is not used now. Reconsider when the glue size grows: confirmed. Recorded here, not in constraints.md, because it is our choice, not an external limit.

## Purpose
The only code that talks to JavaScript: typed C++ wrappers and one sink for messages from JS.
It is NOT portal logic (browser_games_portal), NOT window or events (platform), and NOT a general JS runtime.

## Public API
Headers in engine/jsbridge/ (no code in headers beyond declarations).
- `is_web()`: constexpr bool, true on emscripten.
- `set_message_sink(fn)`: `fn` is `move_only_function<void(JsMessage)>` (common). The sink stores the message; it runs no game code.
- `JsMessage`: a plain struct with an integer `id` and up to two numbers. Strings are not passed through the sink (verify size and need).
- Typed wrappers are added one per need, as free functions in `arf::jsbridge`. Each returns a value whose meaning is fixed in its header comment.

## Consumer summary
For agents of other modules that need browser calls.
- Use the typed wrappers only; no JS code is written outside this module (Requirements).
- On desktop each wrapper returns zero, false or an empty value (B2).
- The sink only stores messages; handle them in the loop (B1).
- Arguments are plain values; no code string is built from data (B3).
- Threading: loop thread only; on the web the JS callbacks run on that thread.

## Threading model
Web: one thread; JS callbacks and wrapper calls run on the loop thread. Desktop: wrappers are no-ops and the sink is never called.

## Behavior rules
- B1: A JS callback only calls the sink with a `JsMessage`. It runs no game code and does not call back into the engine.
- B2: On desktop, each wrapper returns its documented no-op value, and `set_message_sink` stores nothing.
- B3: Wrapper arguments are plain values. The JS text inside `EM_ASM` or `EM_JS` is fixed in the source; no code is built from runtime data.
- B4: `EM_ASYNC_JS` is not used until its size cost is measured on the reference device (verify).
- B5: A second `set_message_sink` call replaces the first sink.

## Design rules
- `emscripten.h` and the EM macros appear only in .cpp files of this module.
- Desktop and web bodies live in the same .cpp, selected with `#ifdef __EMSCRIPTEN__`.
- One EM macro per wrapper; no shared JS helper object.

## User messages
None.

## Test strategy
Tests use doctest (ADR-010), in tests/jsbridge_test.cpp, on desktop only.
- Each wrapper returns its no-op value (B2).
- Setting the sink twice keeps only the second one (B5).
Browser behavior (B1, B3, B4) is checked by hand on the reference device. No fakes are needed.

## Decisions
None global.

