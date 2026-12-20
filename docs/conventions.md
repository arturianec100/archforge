# Conventions

Hard limit: 150 lines. C++ style for all engine and game code. Read before writing code.

## Names
- Namespaces: rule in ADR-006. Internals a header must expose are in `arf::<module>::detail`.
  Fakes are in the namespace of what they replace. No namespace aliases.
  Exception to ADR-006: `Clock` lives in `arf`, not in `arf::clock` (module clock).
  Free functions of the math module live in `arf::math` (ADR-021).
- Integer types: `int8_t` to `int64_t`, `uint8_t` to `uint64_t`, `size_t`, `ptrdiff_t`, `intptr_t`, `uintptr_t`
  come from `engine/common/numtypes.h` (ADR-012). Write them unqualified: no `std::`, no `arf::`.
  This holds in code and in every document (module docs, ADRs, chats). Plain `int` where the width does not matter.
  Include `numtypes.h` in any file that uses them.
- Tag types (`XxxTag`, used as `handle<XxxTag>`) are declared in the module whose functions take or return `handle<XxxTag>`.
- Global state (ADR-007): no singleton classes (no `instance()`). Process-wide state is hidden in
  the module behind free functions. Anything that can have several instances is a class.
  A fake is installed through a setter of the module; a test restores the default at its end.
- Class, struct, enum: PascalCase. Enum values: PascalCase.
- Class templates and their traits: snake_case (`annotated`, `method_list`, `strip_annotations_t`, `fixed_string`, `handle`, `observable`, `computed`, `list_patch`). Ordinary classes stay PascalCase (`ReactionHandle`, `Graph`).
  Exception (ADR-021): math value types keep Godot names (Vector3, Quaternion, Basis). Their float aliases are PascalCase; double aliases add the suffix d (Vector3d).
- Type alias: the same case as the type it names (`duration`, `hashed_string`, `small_vector`,
  `expected`), unless the module doc names it otherwise.
- Function, method, variable, parameter: snake_case.
- Variables, fields and parameters that hold coordinates in a named space end with the space: `_world`, `_local`, `_view`, `_clip` (ADR-021). There are no types per space.
- Constant: UPPER_SNAKE_CASE. No prefixes of any kind (no `m_`, `k`, `I`, `Q`).
- Macros: UPPER_SNAKE_CASE with the `ARF_` prefix (ADR-009). The only exception to the line above.
- Private field that has accessors: snake_case with trailing underscore (`count_`).
- Public field: plain name, no accessors (`width`).

## Files
- Layout: `engine/<module>/` and `editor/<module>/`, the same rules for both. A `.h` and its `.cpp` are in the same directory (no separate include/src).
- `engine/topmost.h` and `editor/topmost.h` (with their .cpp) hold code that belongs to no module. No module code there.
- Games are not in this repository: a game includes it as a git submodule. The engine knows no game path.
- snake_case.h / snake_case.cpp. `snake_case.hpp` only for template-only code with no .cpp (2026-12-09). `#pragma once`. Include from the module root: `#include "vfs/path.h"`.
- Do not write the file path or file name in a comment at the top of a file.
- Source files have no license or copyright header. The license is LICENSE.md (Apache-2.0) at the repository root.
- Third-party code copied into the repository (not a submodule): the file is copied unchanged, with its
  own license header and copyright notice. It keeps its upstream file name under the module, with a suffix
  `_upstream` if our wrapper takes the plain name. Do not edit it, do not reformat it, do not add to it.
  Our wrapper file next to it has no header. Each copy has a card in docs/libs/<name>.md (2026-12-09).
- Declarations in .h, definitions in .cpp. Header-only only for templates and tiny inline functions.
- Include order (LLVM): own header, blank line, project, blank line, third party, blank line,
  standard library. Third party headers use `<>`, project headers use `""`.
- Tests: one file per module, `tests/<module>_test.cpp`, never next to the code. `tests/main.cpp` holds only the doctest entry point.

### Where a symbol lives
- A symbol (type, function, macro, constant) lives in the header named after the concept it expresses, not after the code that first needed it; someone who knows the name should guess the header.
- A header may hold many types and functions of one concept: group by concept, never by caller; macros of one family live together.
- Every `.cpp` has a `.h` of the same name, where its public symbols are declared; a `.cpp` without a `.h` holds only internal code (exception: third-party wrappers, above).
- Before adding a symbol, ask where a reader would search for its name; put it there, and create that file if it does not exist.
- A wrapper around an external API is named after the concept it wraps, not after the library.
- A symbol that a module uses from another module is declared in a header of that other module, which the using module lists as a dependency in docs/modules/README.md.

## Build defines
- CMake option `ARF_PLATFORM` takes `web` or `desktop`. The presets set it. It defines `ARF_WEB` or `ARF_DESKTOP`.
- No build define changes entt's hash width: stable ids are 32 bits by default (ADR-028).
- `NDEBUG` is unchanged. `ARF_STRIP_MESSAGES` and `ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS` are CMake options of `archforge_engine` (logging.md).
- Check groups: `ARF_CHECK_<GROUP>` is 1 or 0. Each group is declared with `arf_check_group()` in CMake, and the presets set it on `archforge_engine` (ADR-022). Code never defines it.
- Floating point: every build uses `-ffast-math -fno-finite-math-only` (ADR-020). Do not write code that needs strict IEEE evaluation order or exact bits.

## Formatting
- Opening brace on the same line. `if`, `for`, `while` always have braces.
- 4 spaces, no tabs. Line up to 100 characters.
- A function body is never on one line, even a trivial inline getter. A lambda may be.
- No space before a trailing comment (`}// namespace demo`).
- `.clang-format` in the repository root is the source of truth for everything above.

## Accessors
- Getter `x()`, setter `x(value)`, field `x_`. Bool getters are also `x()` (`visible()`).
- Trivial getters may be inline in the class; anything else goes to the .cpp.
- Decided by ADR-018: plain overloads, no property proxies.

namespace demo {

class Counter {
public:
    explicit Counter(std::string name);
    const std::string& name() const;
    void name(std::string value);
    void increment(int step = 1);

private:
    std::string name_;
    int count_ = 0;
};

}// namespace demo

## Class or struct
- Invariants or logic: `class`, private fields.
- Plain data for serialization and the inspector: `struct`, public fields, default
  initializers, no virtual functions, no constructors. Reflection reads these fields.

struct Settings {
    std::string title;
    int width = 1280;
    bool fullscreen = false;
};

## Annotated fields (ADR-016)
- A reflectable struct writes each attribute inline, at the field: `annotated<float, category("Combat"), range(0.0f, 500.0f)> damage = 10.0f;`.
- No alias for an annotated field type inside a reflectable struct (`using damage_t = annotated<...>`). The attributes stay next to the field.
- Aliases for annotated types are allowed in tests and in `static_assert` checks. To check a field's type, use `decltype(WeaponStats::damage)`, not an alias.
- Generic code gets a field's plain type with `strip_annotations_t<T>`.

## Errors (ADR-009)
No exceptions: no `throw`, no `try`/`catch`. Choose by the source of the failure:
1. Outside data failed (file, user input, parsed data): return `std::optional<T>` if the reason
   does not matter, `expected<T, E>` if it does. `E` is an enum class of the module (a module may
   have several). Use `expected` only in modules that work with outside data, up to their border
   with gameplay code. Do not spread it further.
2. Bad input the caller cannot know beforehand (stale handle, index from data): return empty
   (optional, nullptr, false). This is not a violation. The module doc says what is returned.
3. The caller broke a documented guarantee (null pointer, out of range): `if (!ARF_CHECK(cond,
   "message")) return fallback;`. `check` logs in every build and returns false, so the function
   returns a safe value and goes on. It never crashes. Release wasm: the message is stripped (ADR-009).
   A check that belongs to a group: `ARF_CHECK_IN(group, cond, "message")` (ADR-022). Checks are in check.h.
4. A message for the player is built by a function of the module (its own template per
   function, arguments are plain values). The module doc lists them under "User messages".
5. A function states in its header comment which of 1-3 it uses.

expected<int, ParseStatus> parse_positive(std::string_view text);// 1: reason matters
std::optional<Mesh> find_mesh(MeshHandle handle) const;          // 2: stale handle gives empty
float safe_divide(float a, float b);                             // 3: if (!ARF_CHECK(b != 0, "divide by zero")) return 0.0f;

### Using check
- The condition is the invariant, written as the real expression: `if (!ARF_CHECK(index < size(), "index out of range")) return {};`
- Negate the macro, not the condition. Never pass a literal (`false`, `true`) as the condition: the log shows the condition text, so a literal logs `false`.
- Never write `if (cond) { ARF_CHECK(false, ...); }`. The check is the `if`.
- No side effects in the condition: in a group that is off it is not evaluated (logging B20).
- The message says what was expected; the condition says what was tested.
- A branch that must never run has no condition to show: log it through the logger at error level and return a safe value.

## RTTI
- Code builds with `-fno-rtti` (confirmed in compile_commands.json, 2026-12-12; Q-011 closed). Do not use `dynamic_cast` or `typeid`.
- If you would really like `dynamic_cast`, do not use it: stop and tell the human why.
- Runtime type information comes from reflection (`reflect`, entt meta), only for data
  that is serialized or shown in the inspector. Not for all code.

## Polyfills
- A type from a newer standard (`expected`, `span`, ...) is used through an alias in our own
  namespace that resolves to the final type: the stdlib type or a polyfill. Code never names
  `std::expected` directly, only the alias. Add an alias only when a task says so.
- `expected` is the alias of `tl::expected`, in common (verify: header-only, works without exceptions).
