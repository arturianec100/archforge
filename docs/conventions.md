# Conventions

Hard limit: 110 lines. C++ style for all engine and game code. Read before writing code.
Not covered yet (ask, do not invent): smart pointers and ownership style, logging API, containers.

## Names
- Namespaces (ADR-006): types, aliases and Handle are in `arf`. Free functions over hidden module
  state are in `arf::<module>` (`arf::clock::now()`). Internals that a header must expose are in
  `arf::detail`. Fakes are in the namespace of what they replace. No namespace aliases.
- Global state (ADR-007): no singleton classes (no `instance()`). Process-wide state is hidden in
  the module behind free functions. Anything that can have several instances is a class.
  A fake is installed through a setter of the module; a test restores the default at its end.
- Class, struct, enum, type alias: PascalCase. Enum values: PascalCase.
- Exception: an alias of a library type keeps the library's name and case (`hashed_string`,
  `small_vector`, `expected`), see modules/common.md.
- Function, method, variable, parameter: camelCase.
- Constant: UPPER_SNAKE_CASE. No prefixes of any kind (no `m_`, `k`, `I`, `Q`).
- Private field that has accessors: camelCase with trailing underscore (`count_`).
- Public field: plain name, no accessors (`width`).

## Files
- Layout: `engine/<module>/` and `editor/<module>/`, the same rules for both. A `.h` and its `.cpp` are in the same directory (no separate include/src).
- `engine/topmost.h` and `editor/topmost.h` (with their .cpp) hold code that belongs to no module. No module code there.
- Games are not in this repository: a game includes it as a git submodule. The engine knows no game path.
- snake_case.h / snake_case.cpp. `#pragma once`. Include from the module root: `#include "vfs/path.h"`.
- Do not write the file path or file name in a comment at the top of a file.
- Declarations in .h, definitions in .cpp. Header-only only for templates and tiny inline functions.
- Include order (LLVM): own header, blank line, project, blank line, third party, blank line,
  standard library. Third party headers use `<>`, project headers use `""`.

## Formatting
- Opening brace on the same line. `if`, `for`, `while` always have braces.
- 4 spaces, no tabs. Line up to 100 characters.
- A function body is never on one line, even a trivial inline getter. A lambda may be.
- No space before a trailing comment (`}// namespace demo`).
- `.clang-format` in the repository root is the source of truth for everything above.

## Accessors
- Getter `x()`, setter `x(value)`, field `x_`. Bool getters are also `x()` (`visible()`).
- Trivial getters may be inline in the class; anything else goes to the .cpp.
- (assumed) Use this plain overload form until Q-012 decides on a property type.

```cpp
namespace demo {

class Counter {
public:
    explicit Counter(std::string name);

    const std::string& name() const;
    void name(std::string value);
    bool empty() const;
    void increment(int step = 1);

private:
    std::string name_;
    int count_ = 0;
};

}// namespace demo
```

## Class or struct
- Invariants or logic: `class`, private fields.
- Plain data for serialization and the inspector: `struct`, public fields, default
  initializers, no virtual functions, no constructors. Reflection reads these fields.

```cpp
struct Settings {
    std::string title;
    int width = 1280;
    bool fullscreen = false;
};
```

## Errors (ADR-005)
No exceptions: no `throw`, no `try`/`catch`. Choose by the source of the failure:
1. Outside data failed (file, user input, parsed data): return `std::optional<T>` if the reason
   does not matter, `expected<T, E>` if it does. `E` is an enum class of the module (a module may
   have several). Use `expected` only in modules that work with outside data, up to their border
   with gameplay code. Do not spread it further.
2. Bad input the caller cannot know beforehand (stale Handle, index from data): return empty
   (optional, nullptr, false). This is not a violation. The module doc says what is returned.
3. The caller broke a documented guarantee (null pointer, out of range): `check(condition,
   "message", fallback)`. If the condition is false: in debug it logs in detail and returns
   `fallback` from the enclosing function (`check(condition, "message")` in a void function);
   in release it crashes. Release desktop: file:line to the log, a message for the player.
   Release wasm: silent crash, the message string is not compiled in.
   `check` lives in the logging module. Its name and form (macro or function) are a placeholder.
4. A message for the player is built by a function of the module (its own template per
   function, arguments are plain values). The module doc lists them under "User messages".
5. A function states in its header comment which of 1-3 it uses.

```cpp
expected<int, ParseStatus> parsePositive(std::string_view text);// 1: reason matters
std::optional<Mesh> findMesh(MeshHandle handle) const;          // 2: stale handle gives empty
float safeDivide(float a, float b);                             // 3: check(b != 0, "divide by zero", 0.0f)
```

## RTTI
- Code builds with `-fno-rtti` (assumed, see Q-011). Do not use `dynamic_cast` or `typeid`.
- If you would really like `dynamic_cast`, do not use it: stop and tell the human why.
- Runtime type information comes from reflection (`reflect`, entt meta), only for data
  that is serialized or shown in the inspector. Not for all code.

## Polyfills
- A type from a newer standard (`expected`, `span`, ...) is used through an alias in our own
  namespace that resolves to the final type: the stdlib type or a polyfill. Code never names
  `std::expected` directly, only the alias. Add an alias only when a task says so.
- `expected` is the alias of `tl::expected`, in common (verify: header-only, works without exceptions).
