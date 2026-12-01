# Module: jsbridge

Max 150 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- The module holds the JS text of the project (`EM_ASM`, `EM_JS`, `EM_ASYNC_JS`) when a need appears. Currently it has no functions, because the first milestone needs none: confirmed.
- Other emscripten C API calls (canvas, keyboard, touch and window callbacks) are not here. They live in the module that owns the feature (platform, input): confirmed.
- No message sink from JS to C++. JS reaches C++ only through emscripten C callbacks registered by the owning module: confirmed.
- embind (`emscripten::val`) is not used now. Reconsider when the glue grows: confirmed. Recorded here, not in constraints.md, because it is our choice, not an external limit.

## Purpose
The one place for JavaScript text written by the project. Empty for now.
It is NOT the emscripten C API callbacks (platform, input), NOT portal logic (browser_games_portal), and NOT events (platform).

## Public API
None yet. Each function added here gets a Requirements line first.

## Consumer summary
For agents of other modules. This module has no public API yet, so do not call it.
- A function of this module is added only by the architecture chat, with a Requirements line (Public API).
- Its functions never run game code from a JS callback (B1).
- Threading: loop thread only.

## Threading model
Web: functions run on the loop thread. Desktop: the module is not compiled into desktop builds.

## Behavior rules
- B1: No function of this module runs game code from a JS callback.
- B2: removed (the sink and the desktop no-op wrappers were removed with the sink).
- B3: Arguments are plain values. The JS text is fixed in the source; no code is built from runtime data.
- B4: `EM_ASYNC_JS` is not used until its size cost is measured on the reference device (verify).

## Design rules
- `emscripten.h` and the EM macros appear only in .cpp files of this module.
- The module is compiled only for web builds, with `#ifdef __EMSCRIPTEN__`.
- One EM macro per function; no shared JS helper object.

## User messages
None.

## Test strategy
None yet: the module has no code. A test is added with the first function, and it will need a browser run, not doctest.

## Decisions
None global.

