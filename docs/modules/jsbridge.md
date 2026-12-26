# Module: jsbridge

Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- The module holds the JS text of the project when a need appears. It has one function: copying the text of a page element, called once at startup by bundles to read the manifest (web release only). (confirmed 2026-12-26)
- Other emscripten C API calls (canvas, keyboard, touch and window callbacks) are not here. They live in the module that owns the feature (platform, input). (confirmed)
- No message sink from JS to C++. JS reaches C++ only through emscripten C callbacks registered by the owning module. (confirmed)
- embind (`emscripten::val`) is not used now. Reconsider when the glue grows. (confirmed)

## Purpose
The one place for JavaScript text written by the project, and the one function that reads a page element into C++.
It is NOT the emscripten C API callbacks (platform, input), NOT portal logic (browser_games_portal), and NOT events (platform).

## Public API
- `read_page_element_text(element_id)`: returns a `std::string` with a copy of the text content of the page element with that id; empty if there is no such element. Web builds only.

## Consumer summary
For agents of other modules. This module has one function.
- `read_page_element_text(id)` returns a copy of an element's text, or an empty string when the element is missing (B5).
- The function is called on the loop thread, once at startup, for the manifest element only (B7).
- It never runs game code (B1).

## Threading model
Loop thread only. Web builds only; desktop builds do not compile the module.

## Behavior rules
- B1: No function of this module runs game code from a JS callback.
- B2: removed (the sink and the desktop no-op wrappers were removed with the sink).
- B3: Arguments are plain values. The JS text is fixed in the source; no code is built from runtime data.
- B4: `EM_ASYNC_JS` is not used until its size cost is measured on the reference device (verify).
- B5: The result is a copy taken at the call. The module keeps no reference into JS memory. (default)
- B6: The text is returned unchanged. The module does not parse it; the writer of the page escapes it (bundles, Design rules). (default)
- B7: `read_page_element_text` is called once at startup, before any asset read, and only by bundles for its manifest element. (confirmed in chat)

## Design rules
- `emscripten.h` and the EM macros appear only in .cpp files of this module.
- The module is compiled only for web builds, with `#ifdef __EMSCRIPTEN__`.
- One EM macro per function; no shared JS helper object.
- The lookup uses the page's element lookup by id and the element's text content (default).

## User messages
None.

## Test strategy
None in doctest: the function runs only in the browser. A check by hand on desktop Chrome and Android Chrome: a page with a `<script type="application/json">` element returns its text; a missing id returns an empty string; the `<\/` escape survives a JSON parse.

## Decisions
None global.
