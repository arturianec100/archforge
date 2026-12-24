# Conventions

Hard limit: 150 lines. C++ style for all engine and game code. Read before writing code.
The rule text of each global decision is in docs/decisions.md; its reasons are in docs/decisions-why.md.
This file says how to write code under those rules, with examples. It does not repeat rule text.

## Names
- Namespaces: ADR-006. Internals a header must expose are in `arf::<module>::detail`. Fakes are in the namespace of what they replace. No namespace aliases. Free functions of the math module live in `arf::math`. Exceptions to ADR-006 are named in their module doc.
- Integer types: the names of ADR-012, from `engine/common/numtypes.h`. Include that header in any file that uses them. Plain `int` where the width does not matter.
- Tag types (`XxxTag`, used as `handle<XxxTag>`) are declared in the module whose functions take or return `handle<XxxTag>`.
- Global state: ADR-007. A module that departs from it says so in its own doc.
- Class, struct, enum and their values: PascalCase.
- Class templates and their traits: snake_case (`annotated`, `method_list`, `strip_annotations_t`, `fixed_string`, `handle`, `observable`, `computed`, `list_patch`). Ordinary classes stay PascalCase (`ReactionHandle`, `Graph`). Math value types keep Godot names (ADR-021): float aliases are PascalCase, double aliases add the suffix `d` (`Vector3d`).
- Type alias: the same case as the type it names (`duration`, `hashed_string`, `small_vector`, `expected`), unless the module doc names it otherwise.
- Function, method, variable, parameter: snake_case. A variable or parameter that holds coordinates in a named space ends with the space: `_world`, `_local`, `_view`, `_clip` (ADR-021). There are no types per space.
- Constant: UPPER_SNAKE_CASE, no prefixes (no `m_`, `k`, `I`, `Q`).
- Macros: UPPER_SNAKE_CASE with the `ARF_` prefix (ADR-009). The only exception to the constant rule.
- Private field with accessors: snake_case with trailing underscore (`count_`). Public field: plain name, no accessors (`width`).

## Files
- Layout: `engine/<module>/` and `editor/<module>/`, same rules for both. A `.h` and its `.cpp` share a directory.
- `engine/topmost.h` and `editor/topmost.h` (with .cpp) hold code that belongs to no module.
- Games are not in this repository: a game includes it as a git submodule. The engine knows no game path.
- snake_case.h / snake_case.cpp. `snake_case.hpp` only for template-only code with no .cpp (2026-12-09). `#pragma once`. Include from the module root: `#include "vfs/path.h"`.
- Do not write the file path or file name in a comment at the top of a file. Source files have no license header; the license is LICENSE.md at the repository root.
- Third-party code copied into the repository (not a submodule) is copied unchanged, with its own license header and copyright notice, under its upstream file name in the module (suffix `_upstream` if our wrapper takes the plain name). Do not edit, reformat or add to it. Our wrapper file has no header. Each copy has a card in docs/libs/<name>.md (2026-12-09).
- Declarations in .h, definitions in .cpp. Header-only only for templates and tiny inline functions.
- Include order (LLVM): own header, project headers, third-party headers, standard library, separated by blank lines. Third-party headers use `<>`, project headers use `""`.
- Tests: one file per module, `tests/<module>_test.cpp`, never next to the code. `tests/main.cpp` holds only the doctest entry point.

### Where a symbol lives
- A symbol (type, function, macro, constant) lives in the header named after the concept it expresses, not after the code that first needed it; someone who knows the name should guess the header.
- A header may hold many types and functions of one concept: group by concept, never by caller; macros of one family live together.
- Every `.cpp` has a `.h` of the same name, where its public symbols are declared; a `.cpp` without a `.h` holds only internal code (exception: third-party wrappers, above).
- Before adding a symbol, ask where a reader would search for its name; put it there, and create that file if it does not exist.
- A wrapper around an external API is named after the concept it wraps, not after the library.
- A symbol that a module uses from another module is declared in a header of that other module, which the using module lists as a dependency in docs/modules/README.md.
- Different APIs of one module go to different headers, even when callers use them together.

## Build defines
- CMake option `ARF_PLATFORM` takes `web` or `desktop`; the presets set it; it defines `ARF_WEB` or `ARF_DESKTOP`.
- Check groups: `ARF_CHECK_<GROUP>` is set by the presets, never by code (ADR-022).
- `NDEBUG` is unchanged. `ARF_STRIP_MESSAGES` and `ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS` are CMake options of `archforge_engine` (logging.md).
- Floating-point flags (ADR-020) and the width of stable ids (ADR-028) are fixed by their decisions. Do not write code that needs strict IEEE evaluation order or exact bits.

## Formatting
- Opening brace on the same line. `if`, `for`, `while` always have braces.
- 4 spaces, no tabs. Line up to 100 characters.
- A function body is never on one line, even a trivial inline getter. A lambda may be.
- No space before a trailing comment (`}// namespace demo`).
- `.clang-format` in the repository root is the source of truth for everything above.

## Classes and structs
- Invariants or logic: `class`, private fields. Plain data for serialization and the inspector: `struct`, public fields, default initializers, no virtual functions, no constructors. Reflection reads these fields.

    struct Settings {
        std::string title;
        int width = 1280;
        bool fullscreen = false;
    };

## Accessors
- Getter `x()`, setter `x(value)`, field `x_` (ADR-018). Bool getters are also `x()` (`visible()`).
- Trivial getters may be inline in the class; anything else goes to the .cpp.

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

## Annotated fields
- A reflectable struct writes each attribute inline, at its field (ADR-016).

    struct WeaponStats {
        annotated<float, category("Combat"), range(0.0f, 500.0f)> damage = 10.0f;
    };

- No alias for an annotated field type inside a reflectable struct: the attributes stay next to the field. Aliases are allowed in tests and in `static_assert`. To check a field's type, use `decltype(WeaponStats::damage)`.

## RTTI
- Code builds with `-fno-rtti` (Q-011 closed). Do not use `dynamic_cast` or `typeid`. If you think you need one, stop and tell the human why.
- Runtime type information comes from reflection (`reflect`, entt::meta), only for data that is serialized or shown in the inspector.

## Errors
The rule is ADR-009. How to apply it, by the source of the failure:
- Outside data failed (file, user input, parsed data): return `std::optional<T>` if the reason does not matter, `expected<T, E>` if it does. `E` is an enum class of the module.
- Bad input the caller cannot know beforehand (stale handle): return empty. The module doc says so.
- The caller broke a documented guarantee: `if (!ARF_CHECK(cond, "message")) return fallback;`
- A message for the player is built by a function of the module (a template per function, plain-value arguments). The module doc lists them under "User messages".
- A function states in its header comment which of these it uses.

    expected<int, ParseStatus> parse_positive(std::string_view text);  // outside data, reason matters
    std::optional<Mesh> find_mesh(MeshHandle handle) const;            // stale handle: empty
    float safe_divide(float a, float b);  // if (!ARF_CHECK(b != 0, "divide by zero")) return 0.0f;

### Using check
- The condition is the invariant, written as the real expression: `if (!ARF_CHECK(index < size(), "index out of range")) return {};`
- Negate the macro, not the condition. Never pass a literal (`false`, `true`) as the condition: the log shows the condition text.
- Never write `if (cond) { ARF_CHECK(false, ...); }`. The check is the `if`.
- No side effects in the condition: in a group that is off it is not evaluated (logging B20).
- The message says what was expected; the condition says what was tested.
- A branch that must never run has no condition to show: log it through the logger at error level and return a safe value.

## Polyfills
- A type from a newer standard is used through an alias in our own namespace that resolves to the final type (the stdlib type or a polyfill). Code never names the standard type directly, only the alias. The list of aliases is in common.md. Add an alias only when a task says so.
