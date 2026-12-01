# Module Draft: audio

Exploratory pre-contract draft (precedes `docs/modules/audio.md`).

- **Identity & placement**
  - **Proposed name**: `audio` (alternatives: `sound`, `mixer`, `sfx`)
  - **Roadmap phase(s)**: `P7`
  - **Scope**: Audio playback engine over SDL3 / `SDL_mixer` (plus a `NullAudio` headless backend): SFX one-shots and looping voices, music streaming via `vfs`, basic 3D positional distance/pan attenuation, hierarchical mixer buses and volume/mute controls, pause-mask reaction, and browser WebAudio autoplay-unlock handling.
  - **Non-goals / boundaries**:
    - NOT `game_framework` (does not decide when footsteps, pickups, or ambient zones trigger)
    - NOT `vfs` or `resource_loader` (loads sound clips through `resource_loader` / `vfs`; does not own archive parsing)
    - NOT `browser_games_portal` (exposes mute/pause hooks that portal adapters or app code invoke, without embedding portal SDK logic)
  - **Likely dependencies**: `common`, `math`, `clock`, `logging`, `eventloop`, `platform`, `input` (or gesture unlock notification), `vfs`, `resource_loader`, `config`, `SDL3`, `SDL_mixer` (private inside `.cpp`)
  - **Likely consumers**: `game_framework`, `rigging` (timeline SFX triggers), `ui_rml` (button click SFX), `tween` (volume crossfades), `browser_games_portal` (ad-break mute), `editor_panels` (asset preview)

## 1. Typical features (baseline in popular game engines)
- **Mixer buses (`Master`, `Music`, `SFX`, `UI`, `Voice`)**
  - Hierarchical volume/mute controls (e.g., muting `Master` for portal ads without clobbering user's saved `Music` slider!), smooth fade-in/fade-out over `real_clock()` / `presentation_clock()`
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 7 + Phase 9 settings screen + Phase 12 portal ad mute)
    - **Web / headless note**: Headless `NullAudio` tracks active voice handles, bus gains, and fade states in memory so `doctest` validates mute/pause/bus math without an audio hardware device!
- **One-shot & controlled voice playback (`VoiceHandle`)**
  - Play decoded short SFX with pitch/gain randomization, loop flag, voice stealing / max polyphony limits, stop/pause/resume by `Handle<VoiceTag>`
    - **Game 1 relevance**: `required` (footsteps, hits, UI clicks)
    - **Web / headless note**: Keep active simultaneous voices capped sensibly (e.g., 16–32) so WebAudio nodes don't overload Snapdragon 662 CPU.
- **3D positional audio (listener + emitters)**
  - Single active listener (typically bound to camera or player position/orientation) and world-space emitters with min/max distance attenuation and stereo panning
    - **Game 1 relevance**: `required` (Phase 7 exit criteria: basic 3D positional attenuation)
    - **Web / headless note**: Simple distance curve + stereo pan works reliably across SDL_mixer / WebAudio without expensive HRTF convolution on low-end phones.
- **Background music streaming & browser autoplay unlock**
  - Stream compressed tracks (`.ogg`/`.opus` or `.mp3`) via VFS without decompressing whole 3-minute songs to raw PCM upfront; cleanly unlock WebAudio context on the first user gesture (`pointerdown` / `keydown` / `touchend`)
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 7: browser autoplay-unlock handling)
    - **Web / headless note**: Browser tabs block audio output until user gesture! Pending music tracks must auto-start cleanly once unlocked rather than silently failing permanently.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Procedural audio / lightweight synth sound-variation bank (FMOD/Wwise-style containers)**
  - **What it is**: Random/round-robin clip selection with micro-pitch/volume jitter plus simple low-pass filter (`underwater` / `paused` muffled music effect).
  - **Where seen**: FMOD Studio, Wwise, Godot `AudioStreamRandomizer` + `AudioEffectLowPassFilter`.
  - **Value vs cost for archforge**: Random clip + pitch jitter prevents repetitive footstep fatigue with ~20 lines of code; low-pass filter adds great Game 1 polish if SDL_mixer/WebAudio backend exposes simple DSP cheaply.
  - **Status**: `prototype spike` (random/pitch container cheap; DSP filter `defer (keep seam)`)
- **Geometry-aware occlusion & reverb zones**
  - **What it is**: Raycasting from sound emitters to listener or baking acoustic portal volumes for dynamic indoor/outdoor reverb.
  - **Where seen**: Steam Audio, Resonance Audio, Wwise Spatial Audio.
  - **Value vs cost for archforge**: Far too heavy on mobile WASM CPU and binary size for stylized Game 1.
  - **Status**: `out of scope`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Deterministic autoplay-lock state machine (`PendingUnlock` queue + replay policy)**
  - **Concept**: Models browser WebAudio suspension as a first-class explicit state (`AudioContextState`: `Locked`, `Unlocked`, `SuspendedByFocus`) with clear policy per request: looping music/ambient entered while `Locked` stays queued and starts seamlessly at the exact elapsed offset (or cleanly from start) upon first gesture, while stale short one-shot SFX older than 200 ms are dropped instead of blasting 15 queued clicks simultaneously when the user taps "Play"!
  - **Why meaningful in this module**: Almost every browser game suffers either dead music after first click OR a deafening burst of buffered pre-click sounds when WebAudio unlocks. Modeling the queue explicitly solves both and is 100% testable in `doctest`!
  - **Prerequisite / seam needed**: `platform` / `input` user-gesture notification + `clock::monotonic_now()`.
  - **Feasibility**: `cheap experiment`
- **Multi-owner pause & mute mask (`clock::PauseReason` + independent mute reasons)**
  - **Concept**: Mirrors `clock.md`'s ownership-safe bitmask design for audio muting (`MuteReason`: `UserSetting`, `PortalAd`, `TabHidden`, `FocusLoss`) and ties gameplay-world voices vs UI/music buses cleanly to `clock`'s pause mask (pausing gameplay SFX without cutting pause-menu music or UI clicks!).
  - **Why meaningful in this module**: Prevents bugs where closing a pause menu accidentally unmutes an active portal video ad, or a portal ad forgets the user had muted audio in settings!
  - **Prerequisite / seam needed**: `clock::subscribe_pause` + `MuteReason` bitmask helper.
  - **Feasibility**: `cheap experiment`
- **Headless voice-timeline & attenuation assertions in `doctest`**
  - **Concept**: `NullAudio` simulates voice progression via `clock::dt()`, allowing tests to assert 3D rolloff gain at 10 m vs 100 m, polyphony voice stealing priority, bus mute isolation, and autoplay unlock behavior in CI without sound hardware.
  - **Why meaningful in this module**: Catches audio regressions on Linux headless CI runners that have no ALSA/PulseAudio device.
  - **Prerequisite / seam needed**: `NullAudio` backend implementing the full mixer/voice state machine.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **SDL_mixer / WebAudio isolation & backend abstraction boundary**
  - **Question**: Are `SDL_mixer` types (`MIX_Chunk`, `MIX_Music`, `MIX_Mixer` / SDL3_mixer APIs) hidden completely behind `audio`'s engine types (`SoundHandle`, `VoiceHandle`, `AudioBus`), or exposed to callers?
  - **Candidate options**:
    - Option A: Full isolation (`ADR-003`): public `audio` headers expose only engine types (`SoundAsset`, `VoiceHandle`, `AudioBusId`, `EmitterParams`); `SDL_mixer` / Emscripten WebAudio hooks stay strictly inside `engine/audio/*.cpp`.
    - Option B: Expose `SDL_mixer` handles directly in headers.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `game_framework`, `ui_rml`, `rigging`, `browser_games_portal`, `scene_loader`, `editor_panels`, headless `doctest` suites.
    - **Affected artifacts / data**: Module packs and WASM linker dependencies (swapping `SDL_mixer` for custom WebAudio / miniaudio later if SDL3_mixer WebAssembly quirks surface would break every caller!).
    - **Behavioral breakage**: Leaked `SDL_mixer` globals make `NullAudio` testing impossible and prevent clean browser AudioContext lifecycle handling.
  - **Containment seam (if any)**: Keep `AudioBackend` private behind `audio`'s free-function / `AudioSystem` API (`ADR-007`).
  - **Tentative pick**: Option A (100% isolated `SDL_mixer` behind `audio` handles and `NullAudio` backend).

- **Decoded PCM (`SoundClip`) vs streamed compressed music (`MusicTrack`) resource split**
  - **Question**: Are short sound effects and long background music tracks exposed as distinct asset/playback concepts (due to memory vs CPU decode trade-offs on mobile WASM), or unified under one `Sound` asset?
  - **Candidate options**:
    - Option A: Unified logical `SoundAsset` handle in gameplay/scenes (`play(SoundAssetRef, PlayParams)`), with a cook-time / import flag (`LoadMode::PreloadPCM | StreamCompressed`) stored in `resource_formats` so `audio` chooses optimal buffering transparently without changing caller code!
    - Option B: Completely unrelated `play_sfx` vs `play_music` APIs requiring callers/scenes to rewrite code if a sound switches from preloaded to streamed.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `cooker`, `resource_formats`, `resource_loader`, `scene_loader`, `game_framework`, `editor_panels`.
    - **Affected artifacts / data**: All cooked audio files and `.import.json` recipes.
    - **Behavioral breakage**: Preloading multi-minute stereo PCM blows mobile browser RAM; streaming short footsteps causes decode latency and stutters on single-threaded WASM.
  - **Containment seam (if any)**: Keep one `SoundAsset` handle + `BusId` at call sites, letting `cooker` `.import.json` choose `Preload` vs `Stream` and keeping music-specific crossfade helpers as thin convenience wrappers.
  - **Tentative pick**: Option A (unified `SoundAsset` + bus assignment, with `Preload` vs `Stream` configured in asset metadata).

- **Audio thread model on `wasm32` vs desktop (`SDL_mixer` audio callback safety)**
  - **Question**: How do `audio` voice updates, VFS streaming refills, and browser `emscripten` audio callbacks interact with the single-threaded `wasm32` rule (`docs/constraints.md`)?
  - **Candidate options**:
    - Option A: All public `audio` calls (`play`, `stop`, `set_bus_volume`, `set_listener`) are loop-thread-only (`ADR-007` style like `platform` and `clock`); streaming audio fetches chunks asynchronously via `vfs` on the loop thread and feeds SDL3/SDL_mixer's internal audio stream safely without exposing audio-thread locks to any other engine module!
    - Option B: Call `audio` from arbitrary background threads or demand `SharedArrayBuffer` AudioWorklets on web.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `eventloop`, `vfs`, `rigging`, `game_framework`, `browser_games_portal`.
    - **Affected artifacts / data**: Browser COOP/COEP HTTP headers (requiring `SharedArrayBuffer` breaks embedding inside almost all browser game portals like CrazyGames!).
    - **Behavioral breakage**: Assuming `SharedArrayBuffer` / pthreads fails completely on standard portal iframes!
  - **Containment seam (if any)**: Validate SDL3_mixer WebAssembly playback *without* `-pthread` / `SharedArrayBuffer` in an early Phase 7 spike (falling back to lightweight Emscripten WebAudio JS bridge if needed behind the isolated `audio` API).
  - **Tentative pick**: Option A (loop-thread-only public API, zero `SharedArrayBuffer`/pthread requirement on `wasm32`).
