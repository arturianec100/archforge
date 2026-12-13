#pragma once

#include "common/numtypes.h"

#include <entt/core/hashed_string.hpp>// verify: include path, hash width

namespace arf {

// Compile-time string hash. Use only: creation from a literal, the constexpr
// hash value, comparison (modules/common.md, Design rules).
using hashed_string = entt::hashed_string;

// Inline, so `"name"_hs` works inside arf and after `using namespace arf::literals`.
inline namespace literals {

// Calls the alias, not entt::literals (B4, B5).
// verify: entt has a (const char*, size) constructor.
[[nodiscard]] constexpr hashed_string operator""_hs(const char* str, const size_t size) noexcept {
    return hashed_string{str, size};
}

}// namespace literals

}// namespace arf
