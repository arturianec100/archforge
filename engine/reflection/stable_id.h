#pragma once

#include "common/hashed_string.h"

#include <string_view>

namespace arf {

namespace reflection::detail {

[[nodiscard]] constexpr bool is_ascii(const std::string_view text) noexcept {
    for (const char symbol : text) {
        if (static_cast<unsigned char>(symbol) > 0x7F) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] constexpr hashed_string::hash_type hash_name(const std::string_view name) noexcept {
    return hashed_string{name.data(), name.size()}.value();
}

// Not constexpr and never defined: reaching the call in constant evaluation is a compile error.
void stable_name_is_not_ascii();

}// namespace reflection::detail

// Returned by stable_id() for a rejected name.
inline constexpr hashed_string::hash_type INVALID_STABLE_ID = 0;

// Id of a name written in code. A non-ASCII name does not compile (B14).
[[nodiscard]] consteval hashed_string::hash_type static_stable_id(const std::string_view name) {
    if (!reflection::detail::is_ascii(name)) {
        reflection::detail::stable_name_is_not_ascii();
    }
    return reflection::detail::hash_name(name);
}

// Id of a name known at run time.
// Errors (conventions, 3): a non-ASCII name is reported by check and gives INVALID_STABLE_ID (B14).
[[nodiscard]] hashed_string::hash_type stable_id(std::string_view name);

}// namespace arf
