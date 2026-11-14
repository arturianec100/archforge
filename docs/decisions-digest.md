# Decisions digest

Hard limit: 100 lines. Accepted decisions as short rules. Agents read this, never decisions.md.
The ADR in decisions.md owns the why and the full text; this file is its projection.
If they differ, the ADR wins: fix this file.
Anything not here is not decided. A candidate in open-questions.md is not a decision.

Rules for the architecture chat:
- One block per accepted ADR, in the order of the index in decisions.md, written in the same
  Delta as the ADR. Heading: `## ADR-NNN <short title> [modules]`.
- One line per rule, imperative, no reasons, options or dates. Patterns: "use A, not B",
  "use C instead of D", "do not E".
- Keep every detail an agent needs to write code or tests (names, sizes, limits).
  The rest stays in the ADR.
- Superseded ADR: delete its block and write the new ADR's block. Rejected ADR: no block.
- A fact marked "verify" in the ADR keeps the word "verify" here.

## ADR-001 Identifiers [common, assets]
- Persistent asset reference: `AssetId`, a wrapper class over one integer below 2^53.
  Not a path hash, not a UUID.
- Layout: 32 bits Unix seconds (no custom epoch), 20 bits counter, 1 bit reserved.
  Value 0 means "no asset".
- Generate an AssetId only when an asset is created (editor). Never change it, never tie it to a path.
- The counter starts at a random value in each new second. The editor also checks that the new
  ID is unused in the project.
- One AssetId type for all assets. Check the asset type at run time, not at every use: on scene
  load and save, direct references only (not nested scenes).
- Runtime reference: one template `Handle<Tag>` (index + generation counter).
- Take time for AssetId from the clock module (fake clock in tests).

## ADR-002 Logging [logging, common]
- Use spdlog directly, not an own facade.
- Loggers by topic: main (anything else), assets, engine, game, network (not needed in game 1).
- Sinks by destination: browser console (web), error file next to the executable, detailed file,
  in-memory ring buffer (tests); later editor output widget and in-game console.
- A separate detailed (verbose) default logger exists in every build.
- Trace, debug and info calls go through macros with a compile-time level,
  rest calls go through suitable logger object. In release, trace, debug
  and info are removed; warn, err and critical stay.
- Only the module logging creates and configures loggers and sinks. Other modules only use them.

## ADR-003 Ownership [all]
- Preference order: value, std::unique_ptr, handle (ADR-001), std::shared_ptr.
  std::weak_ptr only together with shared_ptr.
- `T*` and `T&` never own.
- Write std:: pointer types directly, no aliases. Do not write an own or intrusive smart pointer.
- Third-party pointer types stay inside the module that uses them.
- Wrap a C library resource in std::unique_ptr with a custom deleter.
- Asset ownership: see modules/assets.md.

## ADR-004 Default containers [common]
- Use STL containers by default.
- Instead of std::map and std::unordered_map use boost::unordered_flat_map or
  boost::container::flat_map (verify versions and header-only status).
- Use Boost only as separate header-only libraries.
- Reach containers through aliases in common, one small header per container.
