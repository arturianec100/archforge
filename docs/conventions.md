# Conventions

Hard limit: 80 lines. C++ style for all engine and game code. Read before writing code.
Not covered yet (ask, do not invent): smart pointers and ownership style, logging API, containers.

## Names
- Namespace: snake_case, one word if possible (`render`, `vfs`).
- Class, struct, enum, type alias: PascalCase. Enum values: PascalCase.
- Function, method, variable, parameter: camelCase.
- Constant: UPPER_SNAKE_CASE. No prefixes of any kind (no `m_`, `k`, `I`, `Q`).
- Private field that has accessors: camelCase with trailing underscore (`count_`).
- Public field: plain name, no accessors (`width`).

## Files
- snake_case.h / snake_case.cpp. `#pragma once`. Include from the module root: `#include "vfs/path.h"`.
- Do not write the file path or file name in a comment at the top of a file.
- Declarations in .h, definitions in .cpp. Header-only only for templates and tiny inline functions.
- Include order: own header, blank line, standard library, blank line, third party, blank line, project.

## Formatting
- Opening brace on the same line. `if`, `for`, `while` always have braces.
- 4 spaces, no tabs. Line up to 100 characters.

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

}  // namespace demo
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

## Errors: choose by how likely the failure is
1. Likely in normal work (bad user input): return `result<T, E>`.
   `E` is an enum class. `result` has the interface of `std::expected`; the
   implementation is not chosen (a polyfill is allowed). Do not wrap everything in it.
   Exception to the rule: in the vfs module, a missing file is a normal outcome, so the
   check is a separate query `fileExists(path)`. Every other file error throws.
   Reading a file that does not exist throws too.
2. Rare, should not happen in a correct program, or an error from vfs (corrupt data, broken invariant of a whole
   subsystem, any file error except a missing file checked through fileExists) (corrupt data, broken invariant of a
   whole subsystem): throw an exception derived from `std::runtime_error`.
   Never throw in per-frame code. Whether exceptions are enabled in the web build: Q-010.
3. Programmer mistake (bad argument, null pointer, out of range) in cheap hot code such as math:
   `check(condition, "message", fallback)`. If the condition is false, it logs the message and
   returns `fallback` from the enclosing function (`check(condition, "message")` in a void function).
   It never aborts. In release the check is removed and the function continues with no protection
   (assumed: fast but unsafe; the alternative is to keep the early return in release).
   The macro name `check` is a placeholder.
4. A function states in its header comment which of 1-3 it uses.

```cpp
result<int, ParseStatus> parsePositive(std::string_view text);   // 1: bad input is normal
Config loadConfig(const Path& path);                             // 2: throws ConfigError
float safeDivide(float a, float b);                              // 3: check(b != 0, "divide by zero", 0.0f)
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
