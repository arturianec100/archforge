# Module: config

Contract only. Implementation details are read from code.

## Requirements (from the human)
- A module reads its settings as a typed struct with read<T>(). String paths are used only at the borders: command line, URL, editor. (confirmed)
- ProjectConfig layers: compiled defaults, project file, command line (desktop) or URL query (web). (confirmed)
- ProjectConfig is read synchronously at boot. UserSettings load asynchronously through vfs after boot. (confirmed)
- UserSettings is a Resource (ADR-037, tag `config.user_settings`): saved and loaded by the resource module, with its version per type (ADR-027). (decided 2026-12-27)
- Every key is boot_only or live, and classed strategic or numeric (ADR-033). Live changes take effect only at frame start. (confirmed, 2026-12-25)
- Quality presets (low, medium, high) set the numeric defaults of render keys. A key set explicitly by a layer overrides the preset (B15). (confirmed, 2026-12-25)
- Game 1 keys: fixed_step, max_frame_dt, max_device_pixel_ratio, vsync, quality_tier, audio bus volumes, and the render keys listed below. More keys come with the editor phase. (confirmed, 2026-12-25)
- UserSettings: audio volumes, mouse sensitivity, quality preset; saved in user://. (confirmed)
- Later, edits from the editor to a debug build go through the same live path. The first version is desktop debug only. No transport is designed here. (confirmed)
- Calibration (at boot and during ads) is not part of this module. Its build switches are CMake options, not keys. (suggested by chat; Q-020)
- Console variables, remote feature flags and file hot-reload are not part of this module. (confirmed)

## Purpose
Holds the engine's and the game's settings: project settings, fixed at boot except live keys, and user settings, saved between sessions. Applies live changes at one defined point of the frame.
NOT: file access (vfs), file format and version of UserSettings (resource), value encoding (serialization), hardware calibration (Q-020), the struct of a section (owned by the module that reads it).

## Public API
- boot(sources): builds the ProjectConfig snapshot from compiled defaults, the project file and the launch arguments. Called once, before any module starts.
- read<T>(): returns a copy of the section T as it is now.
- set_live(path, text): queues a change to a live key. The text is the JSON scalar form used by the project file. The key path and text are checked when queued.
- apply_pending_changes(): applies the queued changes in order. The app calls it once per frame, at frame start.
- on_live_change(callback): subscribes to applied changes; the callback gets the key path.
- UserSettings (Resource, tag `config.user_settings`, version 1): audio volumes, mouse sensitivity, quality preset. Loaded and saved through resource's load_resource and save_resource.
- load_user_settings() (async) and save_user_settings(): wrappers over resource's functions for the UserSettings file at `user://settings.res`.
- Mutability attributes boot_only (default when absent) and live, and the class attributes strategic and numeric (ADR-033), placed on fields as annotated attributes (ADR-016).

## Render keys (Game 1 defaults; quality presets fill the numeric ones)

| Key | Class | low | medium | high |
|---|---|---|---|---|
| render.quality | strategic (tier) | low | medium | high |
| render.shadows | strategic | off | on | on |
| render.bloom | strategic | off | on | on |
| render.shadow_map_size | numeric | 512 (unused while shadows off) | 1024 | 2048 |
| render.shadow_casters | numeric | 0 | 2 | 8 |
| render.shadow_cascades | numeric (v1 accepts 1) | 1 | 1 | 1 |
| render.shadow_distance | numeric, metres | 0 | 40 | 100 |
| render.max_active_lights | numeric | 4 | 8 | 16 |
| render.draw_distance | numeric, metres | 60 | 120 | 300 |
| render.bloom_mips | numeric | 3 | 5 | 6 |
| render.bloom_threshold | numeric, linear HDR | 1.0 | 1.0 | 1.0 |
| render.bloom_intensity | numeric | 0.02 | 0.04 | 0.04 |
| render.msaa_samples | numeric | 0 | 0 | 2 |
| render.exposure_ev100 | numeric | 15 | 15 | 15 |

Also numeric, quality-independent: render.pool_slots (4096, fixed at start), render.max_draw_items (8192, fixed at start), render.arg_block_max_bytes (512), render.ui_max_layers (4), render.ui_msaa_samples (0 on web, 2 on desktop), render.keep_cpu_copy (on). Tone curve values (shoulder, toe, contrast) are numeric, from Khronos PBR Neutral defaults. render.gpu_time (numeric flag): on by default on desktop, off on web until measured on the Nokia 5.4 (renderer B57).

Platform defaults: render.quality is low on web and high on desktop. The numbers are not measured; they are checked with renderer B16 counters on the Nokia 5.4 (low and medium on web) and on the RX 6600 XT and Steam Deck (medium and high on desktop).

## Consumer summary
- Call read<T>() only after boot() has returned. Sections are typed; an unregistered section type does not compile (B1, B5).
- read<T>() returns a copy. A value read in a frame does not change during that frame (B7).
- Live keys change only in apply_pending_changes(), called by the app at frame start. Subscribers are called there, in queue order (B6, B9).
- A strategic live key is applied through the renderer's and materials' rebuild path (ADR-033). A numeric live key applies from the next frame.
- set_live on a boot_only key, an unknown key or a bad value returns false and queues nothing (B8).
- User settings may still be defaults when a session starts. A failed load keeps the defaults (B12).
- Nothing is written to disk without save_user_settings() (B13).
- UserSettings is a Resource: its file format, version and migration are resource's (B14).

## Threading model
boot() runs on the main thread before the loop. read<T>() copies and may be called from any thread after boot. set_live, apply_pending_changes, on_live_change, load and save run on the main thread only. Agrees with docs/constraints.md (single-threaded first game).

## Behavior rules
- B1: Reading a section before boot() returns gives the compiled defaults and reports the misuse with check.
- B2: Layers apply in this order: compiled defaults, quality preset, project file, launch arguments (command line or URL query). A later layer replaces an earlier one per key. (default)
- B3: A key in a layer that is not in the schema is logged as a warning and ignored. (default)
- B4: A value that does not parse or breaks its range attribute is reported with check, ignored, and the earlier layer's value stays. (default)
- B5: read<T>() of a type that is not a section is a compile error (static_assert).
- B6: set_live changes take effect only in apply_pending_changes(), in the order queued.
- B7: Until apply_pending_changes() runs, readers see the old value. No change is applied in the middle of a frame.
- B8: set_live returns false and queues nothing for a boot_only key, an unknown key, or a text that does not parse.
- B9: Subscribers are called once per applied change, after the value is applied, with the key path.
- B10: In a release web build, URL query keys are applied only if they are on the allowlist of the project file; other keys are logged and ignored. (default; proposed by chat)
- B11: Launch arguments are applied in the same way on desktop and web. (default)
- B12: Until user settings load, their defaults are used. A failed load keeps the defaults and is reported with check. (default)
- B13: save_user_settings() saves through resource's save_resource, which replaces the whole file atomically (ADR-026). Without this call, nothing is written.
- B14: A user settings file with another type version is refused by resource (VersionMismatch, resource B10). The defaults stay and the failure is logged with check. Settings have no migration in the game (ADR-027).
- B15: A key set explicitly by a layer overrides the quality preset value of the same key. A change of render.quality alone sets the preset values of every numeric key that no layer set explicitly. (default)
- B16: A quality change (render.quality) is strategic: it is applied at the next frame start through the rebuild path of ADR-033.
- B17: UserSettings stores only fields that differ from their defaults (ADR-037). A setting reset to its default is absent from the file.

## Design rules
- ProjectConfig is a tree of plain aggregates. Each section's defaults are its member initializers. ProjectConfig is not a Resource: it is read from the project file at boot, not saved.
- UserSettings is a Resource (tag `config.user_settings`, version 1), a tree of plain aggregates, with the defaults as member initializers.
- The project file is JSON, embedded in the binary at build time and parsed at boot. The parser is serialization's JSON reader, one object at a time (default).
- Key paths use the reflection path syntax and ASCII names.
- Callers never write fields directly. The only writes are boot(), set_live and load_user_settings.
- Future debug edits from the editor use set_live.
- Every key carries its class attribute: strategic or numeric (ADR-033). A key without a class is a check at boot.
- The user settings file is `user://settings.res`, in the Resource format of resource (JSON in dev, CBOR in release, decided there).

## Test strategy
doctest, one file tests/config_test.cpp (ADR-010). Layers are given as in-memory strings.
- Fakes needed: in-memory vfs backend (from vfs) and an in-memory logging sink (logging); a fake resource load and save that records the values it receives.
- Layer order and per-key override (B2); unknown key (B3); bad and out-of-range value (B4); compile-fail check of an unregistered section (B5). The compile-fail check is an open gap, as in reflection.
- Preset values fill numeric keys; an explicit layer value overrides the preset (B15). A quality change alone resets only keys not set explicitly (B15).
- Live queue: changes are not visible before apply_pending_changes(), and apply in queue order (B6, B7, B9).
- Rejections: boot_only, unknown key, bad text (B8).
- Allowlist function tested directly (B10); launch arguments on both platforms share one code path (B11).
- User settings: fake vfs completes the load late; defaults hold until then (B12). Save goes through resource's save_resource and writes once (B13). A file of another version is refused and the defaults stay (B14). A reset field is absent from the saved file (B17).
- A key without a class attribute gives a check at boot.

## Decisions
- Global: ADR-007 (process-wide state as free functions), ADR-009 (check), ADR-016 (annotations), ADR-025 (paths), ADR-026 (atomic writes), ADR-027 (versions per type), ADR-033 (strategic and numeric classes), ADR-037 (UserSettings is a Resource).
- Module decisions, 2026-12-25 (no ADR): the render key table and platform defaults; the preset layer (B2, B15).
- Module decisions, 2026-12-27 (no ADR): UserSettings is a Resource with tag `config.user_settings`; ProjectConfig is not saved.
- Open, not blocking this contract: Q-020 (calibration module boundary), Q-021 (boot calibration cost), Q-022 (ad-time calibration events).
