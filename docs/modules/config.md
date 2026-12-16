# Module: config

Max 120 lines (docs/README.md). Contract only. Implementation details are read from code.

## Requirements (from the human)
- A module reads its settings as a typed struct with `read<T>()`. String paths are used only at the borders: command line, URL, editor. (confirmed)
- ProjectConfig layers: compiled defaults, project file, command line (desktop) or URL query (web). (confirmed)
- ProjectConfig is read synchronously at boot. UserSettings load asynchronously through vfs after boot. (confirmed)
- Every key is `boot_only` or `live`. Live changes take effect only at frame start. (confirmed)
- Game 1 keys, all live: fixed_step, max_frame_dt, max_device_pixel_ratio, vsync, quality_tier, audio bus volumes. More keys come with the editor phase. (confirmed)
- UserSettings: audio volumes, mouse sensitivity, quality preset; saved in user://. (confirmed)
- Later, edits from the editor to a debug build go through the same live path. The first version is desktop debug only. No transport is designed here. (confirmed)
- Calibration (at boot and during ads) is not part of this module. Its build switches are CMake options, not keys. (suggested by chat; Q-020)
- Console variables, remote feature flags and file hot-reload are not part of this module. (confirmed: Exotic not needed; console variables deferred)

## Purpose
Holds the engine's and the game's settings: project settings, fixed at boot except live keys, and user settings, saved between sessions. Applies live changes at one defined point of the frame.
NOT: file access (vfs), encoding (serialization), hardware calibration (Q-020), the struct of a section (owned by the module that reads it).

## Public API
- `boot(sources)`: builds the ProjectConfig snapshot from compiled defaults, the project file and the launch arguments. Called once, before any module starts.
- `read<T>()`: returns a copy of the section T as it is now.
- `set_live(path, text)`: queues a change to a live key. The text is the JSON scalar form used by the project file. The key path and text are checked when queued.
- `apply_pending_changes()`: applies the queued changes in order. The app calls it once per frame, at frame start.
- `on_live_change(callback)`: subscribes to applied changes; the callback gets the key path.
- `load_user_settings()` (async) and `save_user_settings()`: user settings through vfs.
- Mutability attributes `boot_only` (default when absent) and `live`, declared in config and placed on fields as annotated attributes (ADR-016).

## Consumer summary
- Call `read<T>()` only after `boot()` has returned. Sections are typed; an unregistered section type does not compile (B1, B5).
- `read<T>()` returns a copy. A value read in a frame does not change during that frame (B7).
- Live keys change only in `apply_pending_changes()`, called by the app at frame start. Subscribers are called there, in queue order (B6, B9).
- `set_live` on a boot_only key, an unknown key or a bad value returns false and queues nothing (B8).
- User settings may still be defaults when a session starts. A failed load keeps the defaults (B12).
- Nothing is written to disk without `save_user_settings()` (B13).

## Threading model
`boot()` runs on the main thread before the loop. `read<T>()` copies and may be called from any thread after boot. `set_live`, `apply_pending_changes`, `on_live_change`, load and save run on the main thread only. Agrees with docs/constraints.md (single-threaded first game).

## Behavior rules
- B1: Reading a section before `boot()` returns gives the compiled defaults and reports the misuse with `check`.
- B2: Layers apply in this order: compiled defaults, project file, launch arguments (command line or URL query). A later layer replaces an earlier one per key. (default)
- B3: A key in a layer that is not in the schema is logged as a warning and ignored. (default)
- B4: A value that does not parse or breaks its `range` attribute is reported with `check`, ignored, and the earlier layer's value stays. (default)
- B5: `read<T>()` of a type that is not a section is a compile error (static_assert).
- B6: `set_live` changes take effect only in `apply_pending_changes()`, in the order queued.
- B7: Until `apply_pending_changes()` runs, readers see the old value. No change is applied in the middle of a frame.
- B8: `set_live` returns false and queues nothing for a boot_only key, an unknown key, or a text that does not parse.
- B9: Subscribers are called once per applied change, after the value is applied, with the key path.
- B10: In a release web build, URL query keys are applied only if they are on the allowlist of the project file; other keys are logged and ignored. (default; proposed by chat)
- B11: Launch arguments are applied in the same way on desktop and web. (default)
- B12: Until user settings load, their defaults are used. A failed load keeps the defaults and is reported with `check`. (default)
- B13: `save_user_settings()` replaces the whole file atomically (ADR-026). Without this call, nothing is written.
- B14: A user settings file with another category or version is ignored, logged, and the defaults stay (serialization B8). (default)

## Design rules
- ProjectConfig and UserSettings are trees of plain aggregates. Each section's defaults are its member initializers.
- The project file is JSON, embedded in the binary at build time and parsed at boot. (default)
- The user settings file is JSON in dev builds and CBOR in release builds. (default)
- Key paths use the reflection path syntax and ASCII names.
- Callers never write fields directly. The only writes are `boot()` and `set_live`.
- Future debug edits from the editor use `set_live`.

## Test strategy
doctest, one file `tests/config_test.cpp` (ADR-010). Layers are given as in-memory strings.
- Fakes needed: in-memory vfs backend (from vfs; its name is in vfs.md when written) and an in-memory logging sink (logging).
- Layer order and per-key override (B2); unknown key (B3); bad and out-of-range value (B4); compile-fail check of an unregistered section (B5). The compile-fail check is an open gap, as in reflection.
- Live queue: changes are not visible before `apply_pending_changes()`, and apply in queue order (B6, B7, B9).
- Rejections: boot_only, unknown key, bad text (B8).
- Allowlist function tested directly (B10); launch arguments on both platforms share one code path (B11).
- User settings: fake vfs completes the load late; defaults hold until then (B12). Save writes through a temporary file and a rename (B13). Wrong version is ignored (B14).

## Decisions
- Global: ADR-007 (process-wide state as free functions), ADR-009 (check), ADR-025 (paths), ADR-026 (atomic writes), ADR-027 (settings version).
- Open, not blocking this contract: Q-020 (calibration module boundary), Q-021 (boot calibration cost), Q-022 (ad-time calibration events).
