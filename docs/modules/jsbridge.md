# Module: jsbridge

Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- The module holds the web-only queries that read the page or the wasm memory: the text of one page element (manifest, read by bundles) and the size of the wasm heap (statistics overlay). (confirmed 2026-12-26; heap query confirmed 2027-01-02)
- Other emscripten C API calls (canvas, keyboard, touch and window callbacks) are not here. They live in the module that owns the feature (platform, input). (confirmed)
- No message sink from JS to C++. JS reaches C++ only through emscripten C callbacks registered by the owning module. (confirmed)
- embind (`emscripten::val`) is not used now. Reconsider when the glue grows. (confirmed)

## Purpose
The one place for the web-only queries that read the page or the wasm memory: one page element's text, and the size of the wasm heap.
It is NOT the emscripten C API callbacks (platform, input), NOT portal logic (browser_games_portal), NOT events (platform), NOT the statistics overlay (gui or game).

## Public API
- `read_page_element_text(element_id)`: returns a `std::string` with a copy of the text content of the page element with that id. Empty if there is no such element, and on desktop. Web builds only in effect.
- `wasm_heap_bytes()`: returns the size in bytes of the wasm linear memory, as the runtime has reserved it. 0 on desktop. The statistics overlay reads it; renderer FrameStats has no heap field.

## Consumer summary
For agents of other modules. This module has two functions.
- `read_page_element_text(id)` returns a copy of an element's text, or an empty string when the element is missing or on desktop (B5, B8).
- The text function is called once at startup, for the manifest element only (B7).
- `wasm_heap_bytes()` returns the reserved size of the wasm memory, or 0 on desktop. It is a size, not the bytes in use, and it may grow between two calls (B8, B9).
- Neither function runs game code (B1).

## Threading model
Loop thread only. Both functions return at once; neither waits on a thread.

## Behavior rules
- B1: No function of this module runs game code from a JS callback.
- B2: removed (the JS sink and its desktop no-op wrappers were removed with the sink).
- B3: Arguments are plain values. The JS text is fixed in the source; no code is built from runtime data.
- B4: `EM_ASYNC_JS` is not used until its size cost is measured on the reference device (verify).
- B5: `read_page_element_text` returns a copy taken at the call. The module keeps no reference into JS memory. (default)
- B6: The text is returned unchanged. The module does not parse it; the writer of the page escapes it (bundles, Design rules). (default)
- B7: `read_page_element_text` is called once at startup, before any asset read, and only by bundles for its manifest element. (confirmed in chat)
- B8: On desktop both functions return at once: empty text and 0, with no log. (default)
- B9: `wasm_heap_bytes` gives the reserved size. A caller reads it each time it needs a value; no value is cached. (default)
- B10: `wasm_heap_bytes` makes no JS call and has no side effects. (default)

## Design rules
- `emscripten.h` and the EM macros appear only in .cpp files of this module.
- The module is compiled in every build. Its web code is behind `#ifdef __EMSCRIPTEN__`; the desktop code returns the values of B8. (default)
- One EM macro per JS text; no shared JS helper object.
- The text lookup uses the page's element lookup by id and the element's text content (default).
- The heap size uses `emscripten_get_heap_size` (verify).

## User messages
None.

## Test strategy
doctest, desktop builds only: B8 (both functions return empty text and 0, with no log) and the desktop side of B10.
Web path, checked by hand on desktop Chrome and Android Chrome: a page with a `<script type="application/json">` element returns its text; a missing id returns an empty string; the `<\/` escape survives a JSON parse; `wasm_heap_bytes` grows after a large allocation and does not shrink while the page runs.

## Decisions
- Module decisions, 2027-01-02 (no ADR): the heap query is in this module; the module is compiled in every build (B8).
- None global.
