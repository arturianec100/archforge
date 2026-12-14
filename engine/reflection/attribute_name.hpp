#pragma once

#include "common/numtypes.h"
#include "reflection/stable_id.h"

#include <reflect>

#include <array>
#include <concepts>
#include <string_view>

namespace arf {

namespace reflection {

namespace detail {

[[nodiscard]] constexpr bool is_upper(const char symbol) noexcept {
    return symbol >= 'A' && symbol <= 'Z';
}

[[nodiscard]] constexpr bool is_lower(const char symbol) noexcept {
    return symbol >= 'a' && symbol <= 'z';
}

[[nodiscard]] constexpr bool is_digit(const char symbol) noexcept {
    return symbol >= '0' && symbol <= '9';
}

// True where CamelCase starts a new word: "AssetType", "HTTPServer", "Vector3Size".
// "Vector2D" stays one word: vector2d.
[[nodiscard]] constexpr bool starts_word(const std::string_view text, const size_t index) noexcept {
    if (index == 0 || !is_upper(text[index])) {
        return false;
    }
    const char previous = text[index - 1];
    const bool before_lower = index + 1 < text.size() && is_lower(text[index + 1]);
    return is_lower(previous) || (before_lower && (is_upper(previous) || is_digit(previous)));
}

[[nodiscard]] consteval size_t snake_case_size(const std::string_view text) {
    size_t size = text.size();
    for (size_t index = 0; index < text.size(); ++index) {
        size += starts_word(text, index) ? 1 : 0;
    }
    return size;
}

template <class T>
[[nodiscard]] consteval auto snake_case_type_name() {
    constexpr std::string_view SOURCE = ::reflect::type_name<T>();
    std::array<char, snake_case_size(SOURCE)> result{};
    size_t out = 0;
    for (size_t index = 0; index < SOURCE.size(); ++index) {
        if (starts_word(SOURCE, index)) {
            result[out++] = '_';
        }
        const char symbol = SOURCE[index];
        result[out++] = is_upper(symbol) ? static_cast<char>(symbol - 'A' + 'a') : symbol;
    }
    return result;
}

// Static storage for the views returned by attribute_name().
template <class T>
inline constexpr auto SNAKE_CASE_TYPE_NAME = snake_case_type_name<T>();

}// namespace detail

// Any class can be an attribute (B17).
template <class A>
concept attribute_type = std::is_class_v<A>;

}// namespace reflection

// The stable name of an attribute: the type name in snake_case, without namespaces and template
// arguments. An optional `static constexpr std::string_view NAME` replaces it, for example to keep
// the id of a renamed type.
template <reflection::attribute_type A>
[[nodiscard]] consteval std::string_view attribute_name() {
    if constexpr (requires { { A::NAME } -> std::convertible_to<std::string_view>; }) {
        return A::NAME;
    } else {
        const auto& text = reflection::detail::SNAKE_CASE_TYPE_NAME<A>;
        return std::string_view{text.data(), text.size()};
    }
}

// The id of an attribute (B17). A non-ASCII name does not compile (B14).
template <reflection::attribute_type A>
[[nodiscard]] consteval hashed_string::hash_type attribute_id() {
    return static_stable_id(attribute_name<A>());
}

}// namespace arf
