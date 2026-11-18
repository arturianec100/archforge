# Open questions

Rules:
- One question per entry. Max 8 lines.
- A "candidate" choice from the stack lives here until an ADR accepts it.
- When decided: delete the entry and write an ADR that says "Closes: Q-NNN".
- IDs are never reused.
- Field labels are bold with a colon. Each field line ends with two spaces (line break).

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

### Q-002: Does Diligent Engine work well enough in the browser?
**Asked:** 2026-11-12  
**Blocks:** the renderer design, every graphics module  
**Options:** Diligent (WebGL2/GLES now, WebGPU/Vulkan later) / own light GLES renderer  
**How to decide:** spike: build a triangle and a textured model with Diligent via emcc;
measure wasm size (brotli) and startup on the reference device. Fail if it breaks
the "Good" budget on its own (verify against constraints.md)  
**Leaning:** Diligent (unverified)

### Q-003: Own GLES renderer as the fallback: what is its scope?
**Asked:** 2026-11-12  
**Blocks:** nothing yet (only matters if Q-002 fails)  
**Options:** minimal (forward, low poly, few materials) / design it as a second backend anyway  
**How to decide:** decided after Q-002; the spike result sets the scope  
**Leaning:** none

### Q-004: Which JSON library?
**Asked:** 2026-11-12  
**Blocks:** serialization module, editor save/load  
**Options:** yyjson / RapidJSON / other  
**How to decide:** spike: parse and write a 1 MB file; compare wasm size added, speed,
and how easy it is to hide behind our abstract writer/reader  
**Leaning:** none

### Q-005: Which binary format with integer keys?
**Asked:** 2026-11-12  
**Blocks:** serialization module, network format  
**Options:** CBOR / own format / other  
**How to decide:** write the same sample data in each; compare size, speed, code needed.
Check that integer keys are supported cleanly  
**Leaning:** CBOR (unverified)

### Q-006: Own runtime asset format and offline converter, or load glTF directly?
**Asked:** 2026-11-12  
**Blocks:** asset pipeline, loading budget in constraints.md  
**Options:** own binary format + converter / glTF/glb at runtime (cgltf) / both (glb in dev, own in release)  
**How to decide:** measure load time and size for one real model on the reference device;
meshoptimizer is a candidate for compression (verify)  
**Leaning:** none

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

### Q-011: Build with -fno-rtti?
**Asked:** 2026-11-12  
**Blocks:** docs/conventions.md (RTTI), library choices  
**Options:** -fno-rtti everywhere / allow RTTI in the desktop editor only / allow everywhere  
**How to decide:** check that entt, reflect, Jolt, SDL3 and the chosen renderer build with
-fno-rtti (verify); measure wasm size difference  
**Leaning:** -fno-rtti (unverified)

### Q-012: A property type for accessors?
**Asked:** 2026-11-12  
**Blocks:** docs/conventions.md (Accessors)  
**Options:** plain overloads x() and x(value) / a template Property<Getter, Setter> whose
operator() returns a proxy, so that obj->x() = value and read through obj->x() both work  
**How to decide:** write one real class both ways; compare error messages, compile time, and how
a weak model handles each; check inspector and reflection integration  
**Leaning:** plain overloads for now

### Q-014: How does the resources module know which AssetIds are used in the project?
**Asked:** 2026-11-14  
**Blocks:** the resources header, rule B3 of modules/resources.md  
**Options:** scan asset metadata through the VFS at start / keep an index file / the caller passes the set  
**How to decide:** the engine must do it without the editor; compare startup cost of a scan on the reference device (verify) with the cost of keeping an index consistent  
**Leaning:** none

### Q-015: What happens to a skipped scene reference (wrong asset type) at save?
**Asked:** 2026-11-14  
**Blocks:** rule B5 of modules/resources.md, scene save  
**Options:** kept as AssetId 0 and saved as 0 (the data is lost) / kept with its original ID, not loaded, saved unchanged / the scene is marked not saveable  
**How to decide:** human choice; the cost is lost data versus a broken reference living on  
**Leaning:** none

### Q-016: Custom event loop: what API and what scope?
**Asked:** 2026-11-18  
**Blocks:** the platform module (main loop), async loading, the clock module  
**Options:** own loop with a browser-like API (timers, tasks, events), C++20 coroutines and async io / thin wrapper over the emscripten and SDL callbacks / own loop running on top of those callbacks  
**How to decide:** spike: coroutines under emcc with -fno-exceptions (verify), code size, how async VFS loading fits the loop  
**Leaning:** own loop (the human's wish, not sure yet)
