# Module: resources

**Status:** planned
Max 120 lines. Contract only. Implementation details are read from code.

## Requirements (from the human)
- AssetId is stored in files, never changes, is not tied to a path: confirmed (ADR-001).
- The engine, not only the editor, loads and saves scenes and creates AssetIds: confirmed.
- A scene reference of the wrong asset type is skipped and logged: confirmed.
- What happens to a skipped reference when the scene is saved: not decided (Q-015).

## Purpose
Owns AssetId and the type check of asset references in scenes.
It is NOT file reading (that is vfs). Ownership of loaded resources is not decided;
it is decided when a roadmap task needs it (ADR-003 points to this doc).

## Public API
Header: not written yet (interface-first, next topic).
- AssetId: wrapper class over one integer below 2^53. Value 0 means "no asset".
- Generation of a new AssetId (uses the clock module).
- The check of the direct asset references of a scene at load and save.

## Dependencies
- **Uses:** [common](common.md), clock (doc not written yet), [logging](logging.md)
- **Used by:** scene and loading modules (not designed yet)

## Threading model
Single-threaded in the first games (docs/constraints.md). Which threads may call it
in a multithreaded design: not decided.

## Behavior rules
- B1: AssetId 0 means "no asset". A default-constructed AssetId is 0 (suggested).
- B2: A generated AssetId is never 0 (suggested).
- B3: A generated AssetId differs from every AssetId already used in the project.
  How the set of used IDs is known: Q-014.
- B4: At scene load and save, each direct asset reference is checked against the expected asset type.
- B5: A reference with a wrong type is skipped. The rest of the scene is processed.
  A record goes to the resources logger (level warn, suggested).
- B6: References inside nested scenes are not checked at the load or save of the outer scene.

## Design rules
- AssetId layout in one integer: 32 bits Unix seconds (no custom epoch), 20 bits
  counter, 1 bit reserved. Total below 2^53.
- The counter starts at a random value in each new second.
- One AssetId type for all assets. The asset type is not part of the ID.
- Runtime references use Handle<Tag> from common. They are not AssetId.

## User messages
To be listed when the header is written (functions that build texts for the player, ADR-005).

## Test strategy
To be written by the roadmap chat.

## Decisions
ADR-001, ADR-003, ADR-005, Q-014, Q-015
