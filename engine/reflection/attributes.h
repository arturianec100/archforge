#pragma once

#include "common/fixed_string.hpp"
#include "common/numtypes.h"
#include "reflection/attribute_name.hpp"
#include "reflection/stable_id.h"

#include <entt/core/type_info.hpp>

#include <string_view>
#include <type_traits>

namespace arf {

namespace reflection {

struct HiddenInInspector {};

struct ReadOnly {};

struct NoSave {};

struct Range {
    double min = 0.0;
    double max = 0.0;
};

struct Step {
    double value = 0.0;
};

// Text attributes as readers see them. The view points to static storage.
struct Unit {
    std::string_view text;
};

struct Tooltip {
    std::string_view text;
};

struct Category {
    std::string_view text;
};

struct Name {
    std::string_view text;
};

struct AssetType {
    entt::type_info type;
};

namespace detail {

// Declaration forms: what annotated<> stores as a template argument. read() gives the reader form.
// read() must be called on the template parameter object itself, never on a copy: the view
// points into it.
template <class Read, size_t N>
struct text_literal {
    using declares = Read;

    fixed_string<N> text;

    [[nodiscard]] constexpr Read read() const noexcept {
        return Read{text};
    }
};

template <class T>
struct asset_type_literal {
    using declares = AssetType;

    [[nodiscard]] constexpr AssetType read() const noexcept {
        return AssetType{entt::type_id<T>()};
    }
};

// The type readers ask for: a declaration form names it in `declares`.
template <class Declared>
struct attribute_of {
    using type = Declared;
};

template <class Declared>
    requires requires { typename Declared::declares; }
struct attribute_of<Declared> {
    using type = typename Declared::declares;
};

template <class Declared>
using attribute_of_t = typename attribute_of<std::remove_cvref_t<Declared>>::type;

// Not constexpr and never defined: a compile error in constant evaluation.
void range_min_is_greater_than_max();

}// namespace detail
}// namespace reflection

// Values used in a field declaration.
inline constexpr reflection::HiddenInInspector hidden_in_inspector{};
inline constexpr reflection::ReadOnly read_only{};
inline constexpr reflection::NoSave no_save{};

template <class T>
inline constexpr reflection::detail::asset_type_literal<T> asset_type{};

[[nodiscard]] consteval reflection::Range range(const double min, const double max) {
    if (min > max) {
        reflection::detail::range_min_is_greater_than_max();
    }
    return {min, max};
}

[[nodiscard]] consteval reflection::Step step(const double value) {
    return {value};
}

template <size_t SIZE>
[[nodiscard]] consteval auto unit(const char (&text)[SIZE]) {
    return reflection::detail::text_literal<reflection::Unit, SIZE - 1>{fixed_string{text}};
}

template <size_t SIZE>
[[nodiscard]] consteval auto tooltip(const char (&text)[SIZE]) {
    return reflection::detail::text_literal<reflection::Tooltip, SIZE - 1>{fixed_string{text}};
}

template <size_t SIZE>
[[nodiscard]] consteval auto category(const char (&text)[SIZE]) {
    return reflection::detail::text_literal<reflection::Category, SIZE - 1>{fixed_string{text}};
}

// The serialization key of a field (B15), so it must be ASCII (B14).
template <size_t SIZE>
[[nodiscard]] consteval auto name(const char (&text)[SIZE]) {
    static_cast<void>(static_stable_id(text));
    return reflection::detail::text_literal<reflection::Name, SIZE - 1>{fixed_string{text}};
}

}// namespace arf
