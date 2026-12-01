# Module Draft: savegame

Exploratory pre-contract draft (precedes `docs/modules/savegame.md`).

- **Identity & placement**
  - **Proposed name**: `savegame` (alternatives: `saves`, `progression`, `profile_storage`)
  - **Roadmap phase(s)**: `P2`, `P11`
  - **Scope**: Player progression save/load slot manager built on `reflection`, `serialization`, and `vfs` (`user://`): async save/load/delete/list slots, atomic write + backup slot rotation, persistence across browser page reloads (IndexedDB), schema versioning/migration hooks, and lightweight runtime entity/checkpoint delta serialization.
  - **Non-goals / boundaries**:
    - NOT `vfs` (does not implement IndexedDB or OS file IO directly; reads/writes through `user://`)
    - NOT `config` (does not store graphics tier, audio volume, or keybindings unless explicitly separated as user settings)
    - NOT `scene_loader` (does not serialize authored level geometry/prefabs; saves player progression, flags, inventory, and modified world entity deltas)
  - **Likely dependencies**: `common`, `clock`, `logging`, `eventloop`, `reflection`, `serialization`, `vfs`, optional `ecs` (only if world delta helper lives here rather than `game_framework`)
  - **Likely consumers**: `game_framework`, `ui_rml` (save slot selection screen), `loading_screen`, `telemetry` (optional storage failure diagnostics)

## 1. Typical features (baseline in popular game engines)
- **Multiple save slots & slot metadata header**
  - Fast slot summary header (`slot_id`, `player_level_name`, `playtime_seconds`, `saved_utc_time` from `clock::time_now()`, `schema_version`, optional thumbnail/chapter tag) readable without parsing the entire payload
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 2 & 11: save/load game progress to `user://`)
    - **Web / headless note**: Tested headlessly using `MemoryVfs` + `eventloop::FakeLoop` in `doctest` (including browser reload simulation where a new `SaveManager` mounts over existing `MemoryVfs` bytes!).
- **Async save / load / delete via `eventloop::Task` & `vfs` (`user://`)**
  - Non-blocking `save_slot`, `load_slot`, `list_slots`, `delete_slot` returning `Task<expected<..., SaveError>>`, using CBOR (release) or JSON (dev) cleanly via `serialization`
    - **Game 1 relevance**: `required` (`_GLOBAL_ROADMAP.md` Phase 2 exit: save to `user://` persists across page reload)
    - **Web / headless note**: Must handle IndexedDB blocking/private browsing gracefully via `SaveError` (`StorageUnavailable`, `QuotaExceeded`, `CorruptData`, `UnsupportedVersion`).
- **Schema versioning, checksum & backup rotation**
  - Keeps primary `slot_N.sav` + rolling `slot_N.bak` (verified checksum/header); automatically falls back to `.bak` if primary is truncated/corrupted; runs `serialization` version migrations on older player saves
    - **Game 1 relevance**: `required` (protects player progress across game updates on browser portals)
    - **Web / headless note**: Pure in-memory/VFS logic; tested by truncating primary bytes in `MemoryVfs` and verifying clean recovery from `.bak`!
- **Coalesced autosave queue**
  - Prevents overlapping concurrent `save_slot` writes if two checkpoints trigger 50 ms apart: finishes current write cleanly, then performs at most one trailing dirty flush
    - **Game 1 relevance**: `required` (prevents IndexedDB write races on single-threaded `wasm32`)
    - **Web / headless note**: Simple single-threaded state machine per slot.

## 2. Exotic features (rare out-of-the-box; usually plugins or middleware)
- **Portal / cloud save export-import string & cross-browser transfer**
  - **What it is**: Exporting a compact compressed/base64 save token (or JSON file download/upload via `jsbridge`) so browser players clearing cookies or switching browsers can back up or transfer their save!
  - **Where seen**: Idle/RPG web games (CrazyGames/itch.io save import/export codes), CrazyGames Cloud Data SDK plugins.
  - **Value vs cost for archforge**: Huge UX safety net on browser portals (where clearing browser data wipes IndexedDB!), and naturally provides a seam for `browser_games_portal` cloud save sync later!
  - **Status**: `defer (keep seam)` (keep save payloads compact and self-contained)
- **Play-session deterministic delta ring buffer (crash/repro save)**
  - **What it is**: Periodically capturing an in-memory save snapshot before risky transitions so dev builds can export exact repro state on a `check` violation.
  - **Where seen**: QA debug tools and roguelike crash-recovery plugins.
  - **Value vs cost for archforge**: Very cheap because saving is already reflection-driven into a byte buffer!
  - **Status**: `prototype spike`

## 3. Unseen features (absent from popular engines, meaningful here)
- **Browser lifecycle auto-flush safety (`PauseRequested` + `visibilitychange` hook)**
  - **Concept**: Because browsers do not guarantee notifying tab close (`platform.md` B18: "closing the tab is not reported and cannot be cancelled"), `savegame` integrates an optional dirty-checkpoint trigger listening for `PauseRequested` (`visibility` hidden) to kick off a fast non-blocking `user://` flush the instant the user switches away or minimizes the mobile browser!
  - **Why meaningful in this module**: Mobile browser tabs are routinely killed by Android/iOS OS memory managers minutes after backgrounding; saving eagerly on visibility-hide protects players from losing recent progress.
  - **Prerequisite / seam needed**: `platform` `PauseRequested` visibility event + `vfs` async IndexedDB write.
  - **Feasibility**: `cheap experiment`
- **Automated save-schema backward-compatibility fixture tests in CI**
  - **Concept**: Keeps frozen `v1`, `v2`, ... golden save blobs inside `tests/fixtures/` and asserts on every CI commit that current `savegame` + `serialization` migrates every historical save format forward cleanly with zero data loss or `check` failures!
  - **Why meaningful in this module**: Silent breaking changes to reflected C++ save structs are one of the easiest mistakes for human devs and AI agents to make; CI fixture tests make breaking existing player saves impossible without updating migrations!
  - **Prerequisite / seam needed**: `serialization` migration hooks + `doctest` fixture loading.
  - **Feasibility**: `cheap experiment`

## 4. Costly changes
> Include **only** architectural, API, semantic, or data-contract choices whose later reversal requires cascading edits across callers, sibling modules, tests, cooked assets, or saved data. Omit cheap/local choices that stay encapsulated behind the module boundary.

- **Save payload scope: Explicit progression/delta model vs full-world ECS dump**
  - **Question**: Does a save file dump every entity/component in the live `ecs::World`, OR serialize an explicit reflected `GameSaveData` (player stats, inventory, active scene ID, checkpoint ID, plus a map of persistent `EntityUid -> StateFlags/Transform` deltas)?
  - **Candidate options**:
    - Option A: Explicit reflected `SavePayload` (`PlayerState`, `WorldStateFlags` / persistent `EntityUid` deltas, current `scene_id` + `checkpoint_id`) applied cleanly on top of freshly loaded `scene_loader` scenes!
    - Option B: Serialize the entire live `ecs::World` as a replacement for `scene_loader`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `game_framework`, `scene_loader`, `ecs`, `serialization`, `savegame`.
    - **Affected artifacts / data**: Every existing player save file in browser `user://`!
    - **Behavioral breakage**: Full-world ECS dumps freeze old level geometry, broken enemy positions, and outdated component layouts permanently inside player saves—shipping any bugfix or art tweak to Level 1 breaks existing players' saves!
  - **Containment seam (if any)**: Always load the authoritative level via `scene_loader`, then apply persistent `SavePayload` deltas matched by stable `EntityUid` (`ecs`/`scene_loader`) and quest/inventory IDs.
  - **Tentative pick**: Option A (explicit `SavePayload` + `EntityUid`-keyed persistent world deltas layered over `scene_loader` levels).

- **Save identity & migration compatibility contract (`schema_version` + format neutrality)**
  - **Question**: What happens when a player loads a save written by an older dev/release build after a struct field was renamed, split, or removed?
  - **Candidate options**:
    - Option A: Explicit monotonic `save_version` integer in the header + registered `serialization` pre-decode migrations (`SerValue` JSON/CBOR tree transform from `vN -> vN+1`), plus identical JSON (dev) and CBOR (release) wire schemas so dev saves and release saves migrate identically.
    - Option B: Unversioned direct struct binary dump / raw C++ `memcpy`.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `serialization`, `savegame`, `game_framework`.
    - **Affected artifacts / data**: Every player save across browser updates.
    - **Behavioral breakage**: Raw binary dumps break across compiler upgrades (`gcc` -> `emcc`), struct padding changes, and any added field, silently corrupting player progress!
  - **Containment seam (if any)**: Keep `SaveHeader` fixed and compact (`magic`, `save_version`, `format: JSON|CBOR`, `crc32`, `metadata`), delegating payload parsing + migration strictly through `serialization`.
  - **Tentative pick**: Option A (versioned checksummed header + `serialization` tree migrations across JSON/CBOR).

- **Slot write serialization & concurrent save race policy**
  - **Question**: What happens if gameplay calls `save_slot(0)` while a previous async `save_slot(0)` IndexedDB transaction is still in flight, or the user quits/reloads mid-save?
  - **Candidate options**:
    - Option A: Per-slot serialized write queue (never run two concurrent `vfs::write_bytes` on the same slot; coalesce pending dirty requests into one follow-up write) + two-file `.sav`/`.bak` rotation so an interrupted write never destroys the last valid checkpoint!
    - Option B: Fire-and-forget parallel `vfs::write_bytes` calls overwriting the single file.
  - **Why changing it later is costly (cascade blast radius)**:
    - **Affected code**: `savegame`, `vfs`, `game_framework`, `ui_rml` (saving indicator spinner).
    - **Affected artifacts / data**: Corrupted IndexedDB save entries.
    - **Behavioral breakage**: Parallel async writes to the same key race unpredictably across browser IndexedDB transactions and desktop `run_io` threads, wiping player saves!
  - **Containment seam (if any)**: Manage a per-slot `SlotWriteState` state machine inside `savegame` and expose `is_saving()` observable status for UI spinner feedback.
  - **Tentative pick**: Option A (per-slot queued atomic writes with `.bak` fallback).
