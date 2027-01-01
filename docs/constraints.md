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
- iOS (iPhone, iPad): no test device is available to the human. Texture support is assumed to match Android (human). The only check is a portal's own test reports, with no guarantee of an answer.

## Textures (WebGL2 reports and desktop, 2026-12-26)
Measured with Chrome on the devices below. Support does not show how fast a format is.
- Nokia 5.4 (Adreno 610, Chrome 156): ETC2 and ASTC yes; S3TC and BC no. 2D limit 4096 px.
- RX 6600 XT (Linux, Chrome 156): ETC2, ASTC, S3TC and BC yes. 2D limit 16384 px.
- Steam Deck (Linux, Chrome 157): ETC2, ASTC, S3TC and BC yes. 2D limit 16384 px.
- Open-source Radeon drivers may report ASTC (and possibly ETC2) and convert it inside the driver. This is a human report, not measured. Desktop does not use ASTC or ETC2 (ADR-035).
- Web 2D texture size limit: 4096 px. The cooker refuses larger web textures (resource_formats B12, ADR-042).
- Texture formats are chosen for Windows as the v1 desktop target (ADR-035). This does not change the platform list above.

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
- Loading a whole game's textures at the start of a level is not allowed: it breaks the load time more than extra libraries in the release wasm do.
- The manifest in the shell HTML is part of the start budget (bundles, Design rules).
- Browsers without WASM SIMD are not supported. The shell checks the transcoder bytes with WebAssembly.validate and shows an unsupported-browser page (ADR-042). The first-level transcode time has no number until it is measured on the Nokia 5.4.

## Threading
- Portal games are single-threaded. Their code must not create threads (std::thread, std::async, pthread).
- The engine may create one io thread on desktop (modules/eventloop.md) and, on web, one Web Worker that runs texture_transcode (ADR-042). The main wasm module of a portal build uses no threads and no SharedArrayBuffer: every engine feature must work there without a thread.
- Tool code (editor, cooker, headless executable) and non-portal games may use the workers module. Its pool size is max(1, std::thread::hardware_concurrency() / 2) (ADR-040).
- The architecture must leave room for multithreaded systems and a future MMO.
  A module doc states which threads may call the module.
- SoA/SIMD (via Highway, to be verified as a choice) may be added before the first game.
  After the first game it is a change to a released engine and needs an ADR.

## Loading and assets
- A virtual file system (VFS) exists from the start. Schemes: res://, user://, cache://, remote:// (ADR-025).
- Loading is asynchronous (required for the web).
- Asset-load log for cutting archives (intro, level1, ...): not in v1; the question is open (Q-031).
- Loading scheme: small start archive, the rest downloads in the background.
- Asset sources: glTF/glb, png, Blender, Krita. Binary sources live in binassets/; git ignores them except their .meta files (ADR-038).
- Cooked resources: native payloads per role (ADR-035); web textures as KTX2, transcoded in a worker (ADR-042).

## Toolchain
- C++20. Compilers: gcc 14, clang 19, latest emcc.
- Build: CMake + Ninja. Separate git repositories, git submodules.
- Fast incremental builds are required: Ninja, ccache, mold or lld.
- Shaders: see ADR-015. DXC is an official binary, pinned by version and SHA-256, downloaded by a script, never kept in git. SPIRV-Cross is the version in DiligentCore/ThirdParty.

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

