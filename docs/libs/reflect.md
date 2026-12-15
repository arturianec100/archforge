# Using `reflect` (qlibs/reflect) — C++20 static reflection

Single-header C++20 library (MIT). Gives compile-time reflection for **aggregates** and **enums** without macros or modifying your types.

- Include: `#include <reflect>` (or `#include "reflect"` or `#include <reflect.hpp>`), namespace `reflect`

## When it works

| Works with | Does NOT work with |
|---|---|
| Aggregates (plain structs, designated init OK) | Classes with user constructors, private members, virtual functions |
| `std::tuple`, `std::pair` (size/visit only; no member names) | Non-aggregate types |
| Enums (scoped and unscoped) | Enum values outside the scanned range |

Limits: max 64 members per struct (default); enum names are found only in `[REFLECT_ENUM_MIN, REFLECT_ENUM_MAX]` = `[0, 128]` by default.

## Quick reference

All functions are `constexpr`; most accept either a type (`f<T>()`) or an object (`f(obj)`).

```cpp
#include <reflect>
#include <string_view>
#include <tuple>
using namespace std::literals;

enum class Color { red, green };
struct Point { int x; int y; Color c; };

constexpr Point p{.x = 1, .y = 2, .c = Color::green};

// Counting
static_assert(reflect::size<Point>() == 3);
static_assert(reflect::size(p) == 3);

// Names
static_assert(reflect::type_name(p) == "Point"sv);
static_assert(reflect::type_name(p.x) == "int"sv);
static_assert(reflect::member_name<0>(p) == "x"sv);      // by index
static_assert(reflect::enum_name(p.c) == "green"sv);

// Access
static_assert(reflect::get<0>(p) == 1);                  // by index
static_assert(reflect::get<"y">(p) == 2);                // by name (string literal NTTP)
static_assert(reflect::index_of<"c", Point>() == 2);
static_assert(reflect::has_member_name<Point, "x">);
static_assert(not reflect::has_member_name<Point, "z">);

// Layout
static_assert(reflect::size_of<"x", Point>()   == 4);
static_assert(reflect::align_of<0, Point>()    == 4);
static_assert(reflect::offset_of<1, Point>()   == 4);

// Conversion
constexpr auto t = reflect::to<std::tuple>(p);           // std::tuple<int,int,Color>
// reflect::to<Other>(p): builds struct Other from members of p with matching NAMES

// Copy matching members between different structs
// reflect::copy(src, dst);            // all same-named members
// reflect::copy<"x">(src, dst);       // only listed members

// Unique id per type
static_assert(reflect::type_id(p.x) != reflect::type_id(p.c));
```

## Iterating members

`for_each` passes the index as a compile-time constant (`I`), usable as a template argument:

```cpp
#include <print>   // or <iostream>

reflect::for_each([&](auto I) {
  std::println("{}.{} = {}",
    reflect::type_name(p),          // "Point"
    reflect::member_name<I>(p),     // "x", "y", "c"
    int(reflect::get<I>(p)));       // value (cast enum to int for printing)
}, p);
```

Lower-level alternative: `reflect::visit(fn, obj)` calls `fn(member0, member1, ...)` with all members as a pack.

```cpp
auto sum = reflect::visit([](auto&&... m) { return (m + ...); }, Pair{1, 2});
```

## Enum range configuration

```cpp
// Option 1: global, before including or via compiler flag
//   -DREFLECT_ENUM_MIN=-1 -DREFLECT_ENUM_MAX=32

// Option 2: per enum (customization point, must be consteval)
enum class Big { a = 1, b = 1024 };
consteval auto enum_min(Big) { return 1; }    // underlying number, not an enum value
consteval auto enum_max(Big) { return 1024; } // underlying number, not an enum value
```

`enum_name(e)` can take an "unknown" fallback string as a template argument: `enum_name<E, "unknown">(e)`.

## Common mistakes (for code generation)

1. **Using it on non-aggregates.** Adding a constructor or private member breaks `size`/`get`/`member_name`.
2. **Forgetting `-std=c++20`** (or an old compiler) — compile errors inside the header.
3. **`get<"name">` with a runtime string** — the name must be a compile-time literal.
4. **Expecting names for tuples/pairs** — `member_name` works for aggregates only.
5. **Enum values out of range** — `enum_name` returns empty/unknown; widen the range or customize `enum_min`/`enum_max`.
6. **Printing enums directly** with `std::println`/`cout` — cast to the underlying type (`reflect::to_underlying(e)`) or use `reflect::enum_name(e)`.
7. **Treating the returned `string_view` as owning** — it points to static storage and is safe to keep, but don't assume null-termination.
8. **More than 64 members** — needs a custom `visit` (requires P1061 binding packs, `auto&& [... ts] = t;`).

## Minimal complete example

```cpp
#include <reflect>
#include <iostream>

struct Config { int port; bool debug; };

int main() {
  Config cfg{.port = 8080, .debug = true};
  reflect::for_each([&](auto I) {
    std::cout << reflect::member_name<I>(cfg) << " = "
              << reflect::get<I>(cfg) << '\n';
  }, cfg);
}
// Output:
// port = 8080
// debug = 1
```

## Related libraries (if `reflect` doesn't fit)

Boost.PFR (struct fields), magic_enum (enum names), glaze, reflect-cpp; long-term: C++26 reflection (P2996).
