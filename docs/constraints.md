# Constraints

Limits we do not choose. Choices between options are in
decisions.md; undecided forks are in open-questions.md.
Numbers marked (estimate) are not measured yet.

## Targets
- Games run in a browser (WebAssembly), on portals like CrazyGames. The mobile browser is the main target.
- Desktop Linux is the development platform and the editor platform. Desktop windows support will be added later.
- Not planned: consoles, native mobile apps. MSVC is ignored.
- Portals need a JS/TS wrapper over the portal SDK, with pause and resume hooks.
- The mobile keyboard may need a JS workaround (an <input> over the canvas).
- Portals block games whose browser fullscreen is not started by a click or touch on a fullscreen button. Web fullscreen therefore uses only that path (confirmed).

## Budgets
Measured on a mobile browser: time from opening the page to the main menu
(download, unpack, wasm compile) and total download size
(wasm compressed with brotli + compressed assets of the first level).

| Grade | Time | Size |
|---|---|---|
| Excellent | 3 s | 5 MB |
| Good | 5 s | 10 MB |
| Normal | 7 s | 15 MB |
| Tolerable | 10 s | 20 MB |

- Anything worse than "Tolerable" by 20% or more (over 12 s or over 24 MB) is unacceptable: optimize before shipping.
- Starting from "Normal", optimization is already worth considering.
- Reference device for all measurements: Nokia 5.4 (Snapdragon 662, Adreno 610).
- Every budget claim in docs must name the device and the date it was measured.

## Threading
- First games are single-threaded. Code must not create threads (std::thread, std::async, pthread).
- Exception: the engine may create one io thread for async io, on desktop only (modules/eventloop.md). The main target is wasm32 without SharedArrayBuffer (no threads): every engine feature must work there without that thread.
- The architecture must leave room for multithreaded systems and a future MMO.
  A module doc states which threads may call the module.
- SoA/SIMD (via Highway, to be verified as a choice) may be added before the first game.
  After the first game it is a change to a released engine and needs an ADR.

## Loading and assets
- A virtual file system (VFS) exists from the start. Schemes: maybe Godot-like res://, user://.
- Loading is asynchronous (required for the web).
- Debug mode writes an asset-load log, used to cut assets into archives (intro, level1, ...).
- Loading scheme: small start archive, the rest downloads in the background.
- Asset sources: glTF/glb, png, Blender, Krita.

## Toolchain
- C++20. Compilers: gcc 14, clang 19, latest emcc.
- Build: CMake + Ninja. Separate git repositories, git submodules.
- Fast incremental builds are required: Ninja, ccache, mold or lld.
- Shaders: see ADR-015.

## Testing
- Tests must run without a GPU and without a window: null window, null renderer,
  in-memory VFS, fake clock (these fakes are required for every module that needs them).
- Tests are derived from the specification, not from the code an agent wrote.

## Development environment
- Debian 13, KDE 6, Wayland + XWayland.
- CPU with 8 threads, 64 GB RAM (16 GB kept as reserve).
- Scale reference: a full Azeroth Core build takes about 30 minutes. Ours must be much faster in the incremental case.

## Agent limits
- Mostly free agent models.
- Nominal context is 1M tokens; the real usable size is unknown (see Q-001).
- Tasks are small: a few minutes or up to about 1M tokens.
- The human reads all code.
- Free Sonnet in web chat has a 5-hour usage limit. Per-function interactive work tires the human, so it is used only for special modules (the reflection core). Keep each session's context small: the module pack, not the whole document set.
