# Open questions

Rules:
- One question per entry. Max 8 lines.
- A "candidate" choice from the stack lives here until an ADR accepts it.
- When decided: delete the entry and write an ADR that says "Closes: Q-NNN".
- IDs are never reused.
- Field labels are bold with a colon. Each field line ends with two spaces (line break).
- An entry marked `Status: not in v1` is not raised by architecture chats until the human opens it. It stays in this file until it is decided or deleted.

---

Form of an entry: docs/templates.md.

---

### Q-001: What is the real usable context of our free agent models?
**Asked:** 2026-11-11  
**Blocks:** the context budget in docs/README.md ("Context for agents")  
**Options:** keep 15k/25k / raise / lower  
**How to decide:** run one fixed task with 10k, 25k and 50k of "Read" content on each model;
count how often it breaks a hard rule or misses an acceptance criterion  
**Leaning:** none

### Q-004: Which JSON library?
**Asked:** 2026-11-12  
**Blocks:** serialization module, editor save/load  
**Options:** yyjson / RapidJSON / other  
**How to decide:** chosen: yyjson (C API, own C++20 wrapper), see serialization.md. Remains open only
until the wrapper passes the int64 and float checks of serialization B5 and B12  
**Leaning:** yyjson (chosen in chat, verify)

### Q-005: Which binary format with integer keys?
**Asked:** 2026-11-12  
**Blocks:** serialization module, network format  
**Options:** CBOR / own format / other  
**How to decide:** chosen: TinyCBOR for CBOR, see serialization.md. Remains open only until the wrapper
passes the integer-key checks of serialization B3  
**Leaning:** TinyCBOR (chosen in chat, verify)

### Q-007: Which audio backend: sdl_mixer or something else?
**Asked:** 2026-11-12  
**Blocks:** audio module  
**Options:** sdl_mixer / SDL3 audio only with our own mixer / other  
**How to decide:** spike in the browser: playback latency, wasm size added, mobile browser
autoplay rules (verify)  
**Leaning:** sdl_mixer (unverified)

### Q-008: When do we move the reflect library to C++26 reflection?
**Asked:** 2026-11-12  
**Blocks:** nothing now  
**Options:** stay on reflect until emcc and gcc/clang support it / switch earlier  
**How to decide:** check compiler support for C++26 reflection in gcc, clang and emcc
(verify); decide only when all three support it  
**Leaning:** stay on reflect

### Q-009: Highway for SIMD: yes or no, and when?
**Asked:** 2026-11-12  
**Blocks:** math and data layout design (SoA)  
**Options:** Highway / plain wasm SIMD / no SIMD in the first games  
**How to decide:** check that Highway builds with emcc and which wasm SIMD
targets work on the reference device (verify); constraints.md allows adding it before the first game  
**Leaning:** Highway (unverified)

### Q-014: Where does the browser fullscreen button live?
**Asked:** 2026-12-02  
**Blocks:** none. Does not block platform or input. Affects only the button placement in
browser_games_portal and the GUI, to be decided when those modules are designed  
**Options:** A. a button drawn by the GUI on the canvas / B. a button in the DOM page shell / C. both, with the portal's own button where a portal requires it  
**How to decide:** check each target portal's fullscreen rule (verify); test that SDL3 fullscreen from a DOM click works on Android Chrome and desktop Chrome; check that the GUI button is reachable while loading  
**Leaning:** B (unverified)

### Q-019: Streaming visitor shared by JSON and CBOR
**Asked:** 2026-12-16  
**Blocks:** a later streaming or transcoding API in serialization; not the contract in serialization.md  
**Options:** A. one visitor interface for both formats, now / B. no shared visitor until a spike of both wrappers exists  
**How to decide:** after the yyjson and TinyCBOR wrappers exist, write one transcode of a sample (JSON to CBOR) with and without a shared visitor; compare code size and wasm size added  
**Leaning:** B

### Q-020: Where does calibration live? [costly]
**Asked:** 2026-12-17  
**Blocks:** the calibration design (not config); config only holds the switches it is given  
**Options:** A. a separate module `calibration` (boot calibration and ad-time calibration, build switches in CMake) / B. inside config  
**How to decide:** the human chooses. Recommendation A: calibration measures and decides; config only stores values and applies live changes. A needs a draft in docs/modules/drafts/  
**Leaning:** A

### Q-021: What does boot calibration measure, and how long may it take?
**Asked:** 2026-12-17  
**Blocks:** the boot calibration contract  
**Options:** A. short GPU and CPU probe during loading / B. static table by GPU string and pixel ratio, no measurement / C. other  
**How to decide:** spike on the Nokia 5.4 and the second test phone: time of a short probe in the browser, in ms, against the 3–10 s budget (constraints.md); the human sets the share of loading time the probe may use  
**Leaning:** none

### Q-022: Which ad events does the portal SDK give, and what runs when no ad shows?
**Asked:** 2026-12-17  
**Blocks:** the ad-time calibration contract  
**Options:** A. measure only after an ad event / B. measure at a fixed time after the first level starts / C. other  
**How to decide:** the human reads the SDK docs of the first portal (ad start, ad end, no ad available); decide the fallback: the boot tier stays in place when no ad shows in a session  
**Leaning:** none

### Q-023: World snapshot and entity ids across processes
**Asked:** 2026-12-17  
**Blocks:** nothing now. Needed for syncing one MMO world between servers of a cluster, not for the editor  
**Options:** A. a binary World snapshot (entt snapshot or storage copy, with reflection) and ids that are valid across processes, designed together / B. only scene files and NodePaths (ADR-029), no snapshot  
**How to decide:** when MMO sync is planned: write a spike that copies a world of 10^4 entities between two processes; measure time and bytes; decide how an id is made unique among servers  
**Leaning:** A, later

### Q-024: Awaiting an entity from another thread
**Asked:** 2026-12-17  
**Blocks:** nothing now. Multithreading comes after the first game  
**Options:** A. an awaiter that resumes on any thread / B. keep `entered(world, entity)` on the loop thread and post results to other threads  
**How to decide:** write real code of an ecs system that waits for an entity in a world, then decide whether the coroutine must run on a worker  
**Leaning:** B until the code exists

### Q-025: How do ECS component writes reach the UI bridge?
**Asked:** 2026-12-19  
**Blocks:** the sampled bindings of gui (whitelist form, gui open item 2); not the contract of observables or ecs  
**Options:** C (chosen 2026-12-25, the UI samples every frame; no change events). Open: the whitelist of properties that sampled bindings may write (gui open item 2)  
**How to decide:** closed when ecs.md and the gui whitelist are written. Then the decision goes to ADR-031 and the entry is deleted

### Q-026: Light window function and tone curve defaults
**Asked:** 2026-12-25  
**Blocks:** the first lighting and post aspects (values, not the contract)  
**Options:** A. Khronos PBR Neutral for the tone curve and the inverse-square window with range falloff as the first lighting aspect / B. other curves and windows, chosen per game  
**How to decide:** the human views the first test scene on the RX 6600 XT and the Steam Deck and sets the numeric defaults in config; the strategic choice is made with the first game  
**Leaning:** A

### Q-027: Quality-tier numbers
**Asked:** 2026-12-25  
**Blocks:** the numeric defaults of config.md (medium and high are not measured)  
**Options:** A. the table in config.md as written / B. other values after measurement  
**How to decide:** renderer and render_extract counters (renderer B16) on the Nokia 5.4 (low, medium on web) and on the RX 6600 XT and Steam Deck (medium, high on desktop); the human sets the values  
**Leaning:** A

### Q-028: Wasm size of sdl_image and zlib
**Asked:** 2026-12-26  
**Blocks:** nothing in bundles. Decides whether zlib and sdl_image's PNG decoder are in the web binary  
**Options:** A. the web runtime reads PNG for some path, so sdl_image and zlib stay / B. the web runtime reads no PNG: every texture is cooked (ADR-035), and sdl_image and zlib are removed from the web build  
**How to decide:** resource_loader.md states whether any web path reads PNG at run time. If none, build the web release without sdl_image and measure the wasm size (size-report.mjs). The editor and cooker use PNG on desktop and do not affect the web build  
**Leaning:** B, if resource_loader.md confirms that no web path reads PNG

### Q-029: Decompressed records in IndexedDB
**Asked:** 2026-12-26  
**Blocks:** resource_loader.md (what a cache read returns). Not the contract of bundles in v1, which stores ZIP bytes  
**Options:** A. keep ZIP bytes as downloaded (current) / B. store decompressed entries: faster reads, larger IndexedDB quota use  
**How to decide:** after the first web release: time of decompression of one entry on Nokia 5.4 and the quota used by one level in IndexedDB; decide when both are measured  
**Leaning:** A

### Q-030: Prefetch of chunks by level prediction
**Asked:** 2026-12-26  
**Status:** not in v1  
**Blocks:** nothing in v1. Unseen 2 of the bundles draft: throttling chunk writes to IndexedDB during frame spikes  
**Options:** A. throttle writes while frame time is high / B. no throttle; writes run at the queue's pace  
**How to decide:** measure micro-stutters on the Nokia 5.4 with the first web release; open only when a stutter is seen  
**Leaning:** B

### Q-031: Asset-log coverage check for bundle cuts
**Asked:** 2026-12-26  
**Status:** not in v1  
**Blocks:** nothing in v1. Unseen 3 of the bundles draft: a check that the intro bundle holds only boot-time assets  
**Options:** A. a dev check that compares the load log with the intro manifest / B. manual review of the load log  
**How to decide:** open when the number of levels makes manual cut review slow; the vfs on_open observer is the data source  
**Leaning:** B

### Q-032: Progressive LOD for large meshes
**Asked:** 2026-12-27  
**Status:** not in v1  
**Blocks:** nothing in v1. Open world levels need it: one mesh of 1 million triangles is about 20 MB before compression (resource_formats)  
**Options:** A. split a mesh into LOD levels and load the coarse level first / B. split a large mesh into regional chunks / C. leave meshes whole and accept the size  
**How to decide:** open with the first open-world level; measure download size and memory per level on the Nokia 5.4  
**Leaning:** none

### Q-035: What decides which assets share a shared chunk?
**Asked:** 2026-12-27  
**Blocks:** bundles.md (chunk section), resource_loader.md, scene_loader.md. ADR-036 keeps the chunk rule open until this is decided  
**Options:** A. the author lists chunk membership by hand / B. cooker builds it from the load log (vfs on_open) and the dependency graph / C. cooker builds it from the scenes that use each asset  
**How to decide:** the human chooses after resource_loader.md and scene_loader.md exist. Measure the intro chunk size and the number of duplicate copies per target under each option  
**Leaning:** none

### Q-037: Which BC7 encoder does cook use?
**Asked:** 2026-12-27  
**Blocks:** cooker design. The format itself is fixed by ADR-035  
**Options:** A. bc7enc / B. ISPC texcomp  
**How to decide:** check the licence and build of both (verify). Spike on the desktop reference machine: encode one 1024 x 1024 colour, normal and ORM source with each; measure time per texture and error on normal maps  
**Leaning:** none until the spike; the choice is cook-only and does not change any payload format
