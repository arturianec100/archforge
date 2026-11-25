# Module: resources

Max 120 lines. Contract only. Implementation details are read from code.
Headers and .cpp files are written from this doc by an implementation agent.

## Requirements (from the human)
- AssetId is stored in files, never changes, is not tied to a path: confirmed.
- The engine, not only the editor, loads and saves scenes and creates AssetIds: confirmed.
- A scene reference of the wrong asset type is skipped and logged: confirmed.
- A skipped reference keeps its original ID, is not loaded and is saved unchanged: confirmed.
- The set of used AssetIds is kept in an index file: confirmed.

## Purpose
Owns AssetId and the type check of asset references in scenes.
It is NOT file reading (that is vfs). Ownership of loaded resources is not decided;
it is decided when a roadmap task needs it (docs/decisions.md, ADR-003).

## Public API
Header: not written yet (interface-first, next topic).
- AssetId: wrapper class over one integer below 2^53. Value 0 means "no asset".
- Generation of a new AssetId (uses the clock module).
- The check of the direct asset references of a scene at load and save.

## Consumer summary
For agents of other modules that reference assets or load scenes. Facts only; the rules below state them.
- `AssetId` is the persistent reference to an asset. Value 0 means "no asset" (B1). A new id is never 0 (B2).
- Runtime code holds `Handle<Tag>` from common, not `AssetId` (Design rules).
- A scene reference of the wrong asset type is skipped with a warning; the rest of the scene loads (B4, B5).
- A skipped reference keeps its id and is written back unchanged on save (B7).
- References inside nested scenes are not checked by the outer scene (B6).
- Threading: single-threaded in the first games (Threading model).

## Threading model
Single-threaded in the first games (docs/constraints.md). Which threads may call it
in a multithreaded design: not decided.

## Behavior rules
- B1: AssetId 0 means "no asset". A default-constructed AssetId is 0 (suggested).
- B2: A generated AssetId is never 0 (suggested).
- B3: A generated AssetId differs from every AssetId already used in the project.
  The set of used IDs comes from the index file (Design rules).
- B4: At scene load and save, each direct asset reference is checked against the expected asset type.
- B5: A reference with a wrong type is skipped. The rest of the scene is processed.
  A record goes to the resources logger (level warn, suggested).
- B6: References inside nested scenes are not checked at the load or save of the outer scene.
- B7: A skipped reference (B5) keeps its original AssetId, is not loaded, and is written back
  unchanged when the scene is saved.

## Design rules
- AssetId layout in one integer: 32 bits Unix seconds (no custom epoch), 20 bits
  counter, 1 bit reserved. Total below 2^53.
- The counter starts at a random value in each new second.
- One AssetId type for all assets. The asset type is not part of the ID.
- Runtime references use Handle<Tag> from common. They are not AssetId.
- The set of used AssetIds is kept in an index file, so the engine works without the editor.
  Format (default for now): one CBOR file with an array of uint64 (depends on Q-005).
  Location and who updates it: not decided.

## User messages
To be listed when the header is written (functions that build texts for the player,
see docs/conventions.md, Errors, item 4).

## Test strategy
To be written by the architecture chat.

## Decisions
Global ADR-003, ADR-009. No module-specific ADRs.

