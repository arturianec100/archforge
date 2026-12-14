#pragma once

#include "common/numtypes.h"
#include "logging/check.h"
#include "reflection/containers.hpp"
#include "reflection/fields.hpp"
#include "reflection/property_path.h"
#include "reflection/runtime_attributes.h"
#include "reflection/wrappers.h"

#include <entt/meta/factory.hpp>
#include <entt/meta/pointer.hpp>
#include <entt/meta/resolve.hpp>

#include <reflect>

#include <array>
#include <string_view>
#include <type_traits>
#include <utility>

namespace arf {

namespace reflection::detail {

// entt keeps names as const char*, so they need static, null-terminated storage.
template <size_t SIZE>
[[nodiscard]] consteval std::array<char, SIZE + 1> terminated(const std::string_view text) {
    std::array<char, SIZE + 1> result{};
    for (size_t index = 0; index < SIZE; ++index) {
        result[index] = text[index];
    }
    return result;
}

template <class T>
inline constexpr auto TYPE_NAME =
    terminated<::reflect::type_name<T>().size()>(::reflect::type_name<T>());

template <class T, size_t INDEX>
inline constexpr auto FIELD_KEY =
    terminated<field_key<T, INDEX>().size()>(field_key<T, INDEX>());

[[nodiscard]] consteval bool is_path_name(const std::string_view text) {
    for (const char symbol : text) {
        if (!is_path_name_character(symbol)) {
            return false;
        }
    }
    return !text.empty();
}

template <class T>
[[nodiscard]] consteval bool are_field_keys_valid() {
    return []<size_t... INDEX>(std::index_sequence<INDEX...>) {
        return (is_path_name(field_key<T, INDEX>()) && ...);
    }(std::make_index_sequence<field_count<T>()>{});
}

template <class T>
[[nodiscard]] consteval bool are_field_ids_unique() {
    return []<size_t... INDEX>(std::index_sequence<INDEX...>) {
        const std::array<hashed_string::hash_type, sizeof...(INDEX)> ids{
            static_stable_id(field_key<T, INDEX>())...};
        for (size_t first = 0; first < ids.size(); ++first) {
            for (size_t second = first + 1; second < ids.size(); ++second) {
                if (ids[first] == ids[second]) {
                    return false;
                }
            }
        }
        return true;
    }(std::make_index_sequence<field_count<T>()>{});
}

template <class F>
[[nodiscard]] constexpr F& plain_value(F& field) noexcept {
    return field;
}

template <class F, auto... Attrs>
[[nodiscard]] constexpr F& plain_value(annotated<F, Attrs...>& field) noexcept {
    return field.value;
}

template <class T, size_t INDEX>
using plain_field_t = std::remove_reference_t<decltype(plain_value(
    ::reflect::get<INDEX>(std::declval<T&>())))>;

template <class T, size_t INDEX>
[[nodiscard]] plain_field_t<T, INDEX>& get_field(T& object) noexcept {
    return plain_value(::reflect::get<INDEX>(object));
}

template <class T, size_t INDEX>
void set_field(T& object, const plain_field_t<T, INDEX>& value) {
    plain_value(::reflect::get<INDEX>(object)) = value;
}

template <class Field>
struct field_attributes {
    static void attach(auto&) {
    }
};

template <class F, auto... Attrs>
struct field_attributes<annotated<F, Attrs...>> {
    static void attach(auto& factory) {
        factory.template custom<AttributeSet>(make_attributes<Attrs...>());
    }
};

template <class T, size_t INDEX>
void register_field(entt::meta_factory<T>& factory) {
    using Field = plain_field_t<T, INDEX>;
    using Value = std::remove_const_t<Field>;
    constexpr hashed_string::hash_type ID = static_stable_id(field_key<T, INDEX>());
    const char* key = FIELD_KEY<T, INDEX>.data();

    if constexpr (!is_holdable<Value>()) {
        static_cast<void>(ARF_CHECK(is_holdable<Value>(),
                                    "field '{}' is not registered: entt cannot hold a container "
                                    "of move-only elements",
                                    key));
    } else {
        if constexpr (container_like<Value> && !has_container_trait<Value>) {
            static_cast<void>(ARF_CHECK(has_container_trait<Value>,
                                        "field '{}' is a container without a trait",
                                        key));
        }
        if constexpr (!std::is_const_v<Field> && std::is_copy_assignable_v<Value> &&
                      is_deeply_copyable<Value>()) {
            factory.template data<&set_field<T, INDEX>, &get_field<T, INDEX>, entt::as_is_t>(ID,
                                                                                             key);
        } else {
            factory.template data<nullptr, &get_field<T, INDEX>, entt::as_is_t>(ID, key);
        }
        field_attributes<field_type_t<T, INDEX>>::attach(factory);
        register_wrappers<Value>();
    }
}

template <class T>
bool register_with_name(const hashed_string::hash_type id, const char* name) {
    static_assert(are_field_keys_valid<T>(),
                  "a field key must be usable in a path: no spaces, '.', '[' or ']'");
    static_assert(are_field_ids_unique<T>(), "two fields have the same key");

    if (id == INVALID_STABLE_ID) {
        return false;// already reported by stable_id()
    }

    const entt::meta_type existing = entt::resolve(id);
    if (!ARF_CHECK(!existing || existing.info() == entt::type_id<T>(),
                   "type name '{}' is already used by another type", name)) {
        return false;
    }

    entt::meta_factory<T> factory{};
    factory.type(id, name);
    [&]<size_t... INDEX>(std::index_sequence<INDEX...>) {
        (register_field<T, INDEX>(factory), ...);
    }(std::make_index_sequence<field_count<T>()>{});
    return true;
}

}// namespace reflection::detail

// Puts the fields of an aggregate into entt::meta under their keys (B15), with their plain types
// and attributes. Call at startup on the main thread; types of nested fields are registered by
// their own calls. A field is read and written only through a non-const object.
// Errors (conventions, 3): a type name taken by another type is reported by check (B14).
template <reflectable T>
bool register_aggregate() {
    constexpr std::string_view NAME = ::reflect::type_name<T>();
    return reflection::detail::register_with_name<T>(
        static_stable_id(NAME), reflection::detail::TYPE_NAME<T>.data());
}

// With an explicit name, for template types or to keep the id of a renamed type.
// The name must be a string literal: entt does not copy it.
template <reflectable T, size_t SIZE>
bool register_aggregate(const char (&name)[SIZE]) {
    return reflection::detail::register_with_name<T>(stable_id(name), name);
}

}// namespace arf
