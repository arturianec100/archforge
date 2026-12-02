# Q-013 input spike (throwaway)

Standalone SDL3 input/fullscreen/event-pump spike. Nothing in `engine/` includes or links it.
No threads. Compiled with `-fno-exceptions -fno-rtti`.

## Versions

- SDL3 native: git submodule `thirdparty/SDL` at commit
  `4efb4a0d95e8187a77f2574d197e6843e483c5bf`, described as `release-3.4.22` (verify tag).
- SDL3 web: emscripten port `sdl3.py`, version `3.4.2` (`release-3.4.2`), enabled with
  `-sUSE_SDL=3` (also `--use-port=sdl3`). Port fetches
  `https://github.com/libsdl-org/SDL/archive/release-3.4.2.zip`.
- gcc/g++ 14.2.0, emcc 7.0.0 (`777e6e5db7b4990bcaeb1b9998ed642cc84e6629`),
  cmake 3.31.6, ninja 1.12.1, node 24.19.0.

## Build

From the repository root:

```sh
cd spikes/input_sdl3
cmake --preset native          # first time only
cmake --build --preset native  # -> build/native/spike_native

cmake --preset emscripten      # first time only
cmake --build --preset emscripten  # -> web/index.html, web/index.js, web/index.wasm
```

The emscripten preset uses the toolchain file from `CMakeUserPresets.json`
(`/home/art/Portable/emsdk/.../Emscripten.cmake`).

Wasm size: **5887 KB raw**, **1384 KB after brotli** (index.js 365147 B, index.html 4709 B).

Native build needed `SDL_X11_XTEST=OFF` and the other optional X11 dependency switches off
(XTEST headers are not installed here). Emscripten 7.0 rejects `-sSHELL_FILE=...`; the
custom shell is passed with `--shell-file=...`.

## Run native

```sh
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/native/spike_native [case] [--selftest]
```

- `case` is one of `K M1 M2 M3 T F1 F2 F3 F4 F5 X P` (default `K`).
- `--selftest` pushes synthetic SDL events; useful with the dummy driver.
- Every log line is on stdout with a timestamp and `[SDL]` / `[EMS]` / `[DOM]` / `[P]` tag.
  A counter summary is printed once per second. The full report is printed at exit.

## Run web / deploy

Copy the whole `spikes/input_sdl3/web/` folder into `gh-pages-preview/` by hand
(it contains `index.html`, `index.js`, `index.wasm`).

Serve over HTTPS (or `localhost`). `navigator.clipboard.writeText` is a secure-context
API, so **Copy report** needs HTTPS/localhost; there is a text-selection fallback.
Fullscreen and pointer lock do **not** require HTTPS, but they need a user gesture.

Page UI: counter block and case buttons at the top; the SDL/emscripten canvas in the
middle; a scrollable, selectable 16 px `<pre>` log at the bottom (last 200 lines).
Fullscreen results are also shown in the visible message line. Buttons: 12 case IDs,
Rel mode, Grab, P: no pump, P: +100 ms, Copy report, Download log.

**Click the canvas first** for keyboard/mouse input tests: the emscripten callbacks are
registered on `#canvas`, so they only see events when the canvas has focus. SDL's own
keyboard handler is registered on the browser window and does not need canvas focus.

### Diagnostic exports (callable from a JS console)

`_spike_push_test_event()`, `_spike_diag_duplicates()`, `_spike_diag_nonpump()`,
`_spike_diag_flags()`, `_spike_diag_latency(kind, which)` where kind 0=K 1=M1 2=T and
which 0=median 1=max (tenths of ms).

## Manual test notes (no fixed order)

- Desktop Linux: Chromium and Firefox, all cases. Native desktop build: K, M1-M3, F1, F2, P.
- Phone: Android Chrome on Nokia 5.4, Firefox for Android if available. Cases K, T,
  F3-F5, X, P over the GitHub Pages HTTPS URL.
- Record browser name/version, OS, device model and time for each run. Use the full
  report from **Copy report** and paste it into the chat.
- Reload the page between cases. Fullscreen state persists across case switches, so
  F3/F4/F5 results otherwise contaminate each other.
- Case X: select X, focus canvas, press keys and click the canvas; compare the
  `[SDL]` and `[EMS]` lines and the "X matched ... duplicates" line in the report.
- Case P: select P, press keys, note the counter "pumps" and the events observed while
  pump was skipped, then toggle "P: +100 ms" and repeat.
- Cases T and F5 require a real touch device; synthetic DOM touch events in headless
  Chromium reached the emscripten canvas callbacks but not SDL's touch path.
