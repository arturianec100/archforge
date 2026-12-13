# Lib: fixed_string

Rules for using the library, not why we chose it (see the module doc).

**Source:** https://github.com/unterumarmung/fixed_string (MIT; copyright and license in the file header)
**Pinned:** tag v0.1.1 (copied, not a submodule; there is nothing to update)
**Status:** accepted        **Link:** modules/common.md (fixed_string)

## What we use it for
A string literal as a non-type template parameter: `NamedAction<"jump">` in input, and field or action
names in reflection. Used by common, input and reflection.

## Namespace and names
- The library puts everything in namespace `fixstr`. The class is `fixstr::fixed_string<N>`, which derives
  publicly from `fixstr::basic_fixed_string<char, N>`.
- Our wrapper `engine/common/fixed_string.hpp` contains exactly:
  `namespace arf { using fixstr::fixed_string; }`
- Use `arf::fixed_string` in our code. Do not write `fixstr::` outside the wrapper.

## Compiler support (upstream README, v0.1.1)
- GCC >= 7.3, Clang >= 5, ICC >= 19.0.1, MSVC >= 14.28.
- Class as a non-type template parameter (what `template <fixed_string Name>` needs): GCC >= 10 and
  VS 2019 16.9 or newer.
- Our toolchain (gcc 14, clang 19) is above these versions.

## Subset we use (the contract)
Only these members are part of our contract. Anything else is not used and not tested.
- Default constructor: empty string, `size() == 0` (B17).
- Constructor from a string literal, through the deduction guide: `fixed_string` deduces `N` from the literal.
- Copy construction and copy assignment.
- Implicit conversion to `std::string_view` with the same content (B18).
- `size()`, `length()`, `max_size()`, `empty()`, `data()`. `size()` is the length without the terminator (B18).
- `operator==` and `operator!=` (with `std::string_view` or another `fixed_string`). Equal content gives equal type (B19).
- The type is structural: its only data member `_data` is public, and the base class is public. This is what
  makes `template <fixed_string Name>` valid.

## Do not use (known broken or wrong in v0.1.1)
- `find`, `rfind`, `find_first_of`, `find_last_of`, `find_first_not_of`, `find_last_not_of`, `compare`,
  `starts_with(string_view)`, `ends_with`, `contains`: they call the non-const private `sv()` from const
  functions. They fail to compile when instantiated.
- `rbegin`, `rend`, `crbegin`, `crend`: the declared return type is `iterator`, not a reverse iterator.
- `find_first_not_of` and `find_last_not_of` with the templated `fixed_string` argument: they call
  `find_first_of` and `find_last_of`, so the result is wrong.
- `substr`, `at`, `front`, `back`, `operator+`, `operator<<`: not in our subset.

## Usage rules
- Do: use it as a template parameter through a literal, `NamedAction<"jump">`.
- Do: convert to `std::string_view` implicitly when you need the text, for example `static constexpr std::string_view name = Name;`.
- Do not: call any member outside the subset above.
- Do not: edit `engine/common/fixed_string_upstream.hpp`. Do not reformat it. Do not add to it.
- Do not: update the copy from upstream by hand without a new version here and a note in the commit.

## Minimal example
template <arf::fixed_string Name>
struct Named {
    static constexpr std::string_view name = Name;
};

using Jump = Named<"jump">;
static_assert(Jump::name == "jump");
static_assert(Jump::name.size() == 4);

## Known pitfalls
- A change of the copied file can break the structural-type rule. Symptom: "is not a valid template argument".
  Fix: keep the copied file as it is; the change goes to a new version here.
- Using a const member from the broken list above fails only at instantiation, so a build can pass until
  some code calls it. Keep the list out of our code.
- Macros: the library defines `FIXSTR_*` macros and the guard `FIXED_STRING_HPP`. This is the library's
  own code and stays as it is (conventions.md, third-party copies).

## Build notes
Header-only. Include path: engine/common. No flags. The header uses `size_t`, `ptrdiff_t` and `std::min`
without including `<algorithm>` directly; it compiles through transitive includes.

## Verified
- 2026-12-09, by reading the header of tag v0.1.1: namespace `fixstr`; class `fixed_string<N>` with public
  base `basic_fixed_string<char, N>`; one data member `_data` (public `std::array<char, N + 1>`); no private
  data members; CTAD deduction guide for `const char (&)[N]`; the broken members listed above.
- 2026-12-09, from the upstream README: the compiler support listed above.
- Compile and run checks of the subset are done by the tests in tests/common_test.cpp (module common).
