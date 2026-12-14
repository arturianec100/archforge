#pragma once

#include "common/numtypes.h"
#include "reflection/annotated.hpp"

#include <reflect>

#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>

namespace arf {

// An aggregate whose fields can be queried (B1, B4): no base classes, no C array members
// (use std::array), at most 64 fields.
template <class T>
concept reflectable = std::is_class_v<T> && std::is_aggregate_v<T>;

template <reflectable T>
[[nodiscard]] consteval size_t field_count() {
    return ::reflect::size<T>();
}

template <reflectable T, size_t INDEX>
[[nodiscard]] consteval std::string_view field_name() {
    return ::reflect::member_name<INDEX, T>();
}

// The declared type, annotated<> included (B3).
template <reflectable T, size_t INDEX>
using field_type_t =
    std::remove_cvref_t<decltype(::reflect::get<INDEX>(std::declval<T&>()))>;

// Calls visitor(index, field) in declaration order (B2). index is a std::integral_constant, so
// `decltype(index)::value` is usable as a template argument.
template <class Object, class Visitor>
    requires reflectable<std::remove_const_t<Object>>
constexpr void for_each_field(Object& object, Visitor&& visitor) {
    constexpr size_t COUNT = field_count<std::remove_const_t<Object>>();
    [&]<size_t... INDEX>(std::index_sequence<INDEX...>) {
        (visitor(std::integral_constant<size_t, INDEX>{}, ::reflect::get<INDEX>(object)), ...);
    }(std::make_index_sequence<COUNT>{});
}

// The serialization key: the name attribute if present, else the member name (B15).
// Its id is static_stable_id(field_key<T, INDEX>()).
template <reflectable T, size_t INDEX>
[[nodiscard]] consteval std::string_view field_key() {
    constexpr std::optional<reflection::Name> CUSTOM =
        attribute<reflection::Name, field_type_t<T, INDEX>>();
    if constexpr (CUSTOM.has_value()) {
        return CUSTOM->text;
    } else {
        return field_name<T, INDEX>();
    }
}

}// namespace arf
