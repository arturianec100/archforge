# Decisions digest

Hard limit: 100 lines. Accepted GLOBAL decisions as short rules. Agents read this, never decisions.md.
The ADR in decisions.md owns the why and the full text; this file is its projection.
If they differ, the ADR wins: fix this file.
Anything not here is not decided here. Rules of one module are in docs/modules/<name>.md;
a candidate in open-questions.md is not a decision.

Rules for the architecture chat:
- Inclusion test: every coding task pays for each line here. A rule goes here only if code in
  most modules can break it (style, ownership, containers, errors, build bans). A rule about one
  module, one class or a few files goes to docs/modules/<name>.md, never here.
- One block per ADR of scope global, in the order of the index in decisions.md, written in the
  same Delta as the ADR. Heading: `## ADR-NNN <short title> [modules]`. At most 8 lines per block.
- One line per rule, imperative, no reasons, options or dates. Patterns: "use A, not B",
  "use C instead of D", "do not E".
- Keep every detail an agent needs to write code or tests (names, sizes, limits).
  The rest stays in the ADR.
- Superseded ADR: delete its block and write the new ADR's block. Rejected ADR: no block.
- A fact marked "verify" in the ADR keeps the word "verify" here.

## ADR-003 Ownership [all]
- Preference order: value, std::unique_ptr, handle (`Handle<Tag>` from common), std::shared_ptr.
  std::weak_ptr only together with shared_ptr.
- `T*` and `T&` never own.
- Write std:: pointer types directly, no aliases. Do not write an own or intrusive smart pointer.
- Third-party pointer types stay inside the module that uses them.
- Wrap a C library resource in std::unique_ptr with a custom deleter.
- Asset ownership: see modules/resources.md.

## ADR-004 Default containers [common]
- Use STL containers by default.
- Instead of std::map and std::unordered_map use boost::unordered_flat_map or
  boost::container::flat_map (verify versions and header-only status).
- Use Boost only as separate header-only libraries.
- Reach containers through aliases in common, one small header per container.

## ADR-005 Error handling [all]
- Do not use exceptions: no throw, no try/catch. Build with -fno-exceptions.
- Failed outside data: return std::optional (value or empty), or `expected` (alias from common,
  tl::expected, verify) when the reason matters. Use `expected` only in modules that work with outside data.
- The error type of `expected` is an enum class of the module. No one global error enum.
- Input the caller cannot know beforehand (stale Handle, index from data): return empty, not a violation.
- Broken guarantee of the caller: contract check `check` from logging (name is a placeholder). Debug logs and returns a safe value, release crashes.

## ADR-006 Namespaces [all]
- Put types (class, struct, enum, aliases, Handle) in namespace `arf`.
- Put free functions over hidden module state in `arf::<module>`, for example `arf::clock::now()`.
- Put what a header must expose but others must not use in `arf::detail`.
- Put fakes and null implementations in the namespace of what they replace.

## ADR-007 Global state [all]
- Do not write singleton classes: no `instance()` or `get()` static getters.
- Hide state that exists once per process in the module and use it through free functions in `arf::<module>`.
- Make anything that can have several instances a class, passed by reference.
- Install a fake through a setter function of the module (name is a placeholder); a test restores the default at its end.
