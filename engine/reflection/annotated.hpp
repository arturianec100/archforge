#pragma once

#include "common/numtypes.h"
#include "reflection/attributes.h"

#include <entt/meta/fwd.hpp>

#include <array>
#include <concepts>
#include <optional>
#include <type_traits>
#include <utility>

namespace arf {

namespace reflection {

// entt objects that carry runtime attributes (runtime_attributes.h).
template <class T>
concept meta_object = std::same_as<T, entt::meta_type> || std::same_as<T, entt::meta_data> ||
                      std::same_as<T, entt::meta_func>;

}// namespace reflection

namespace reflection::detail {

template <class... Attributes>
[[nodiscard]] consteval bool are_ids_unique() {
    const std::array<hashed_string::hash_type, sizeof...(Attributes)> ids{
        attribute_id<Attributes>()...};
    for (size_t first = 0; first < ids.size(); ++first) {
        for (size_t second = first + 1; second < ids.size(); ++second) {
            if (ids[first] == ids[second]) {
                return false;
            }
        }
    }
    return true;
}

}// namespace reflection::detail

// A field value with its attributes (ADR-016). Members of a class T are reached through `value`,
// and so are operators that are templates (std::string ==).
template <class T, auto... Attrs>
    requires(reflection::attribute_type<std::remove_cvref_t<decltype(Attrs)>> && ...)
struct annotated {
    static_assert(reflection::detail::are_ids_unique<
                      reflection::detail::attribute_of_t<decltype(Attrs)>...>(),
        "a field has two attributes with the same id");

    T value{};

    constexpr annotated() = default;

    constexpr annotated(T initial) : value(std::move(initial)) {
    }

    // Lets a field be initialized from what T is initialized from: `= "text"` for a string.
    template <class U>
        requires(!std::same_as<std::remove_cvref_t<U>, annotated> && std::convertible_to<U, T>)
    constexpr annotated(U&& initial) : value(std::forward<U>(initial)) {
    }

    constexpr annotated& operator=(T next) {
        value = std::move(next);
        return *this;
    }

    // Exact match for other sources, so `field = "text"` is not ambiguous.
    template <class U>
        requires(!std::same_as<std::remove_cvref_t<U>, T> &&
                 !std::same_as<std::remove_cvref_t<U>, annotated> && std::assignable_from<T&, U>)
    constexpr annotated& operator=(U&& next) {
        value = std::forward<U>(next);
        return *this;
    }

    constexpr operator T&() noexcept {
        return value;
    }

    constexpr operator const T&() const noexcept {
        return value;
    }
};

static_assert(sizeof(annotated<float, read_only, no_save>) == sizeof(float));

// The plain type of a field (B3). Drops const, volatile and reference.
template <class T>
struct strip_annotations {
    using type = T;
};

template <class T, auto... Attrs>
struct strip_annotations<annotated<T, Attrs...>> {
    using type = T;
};

template <class T>
using strip_annotations_t = typename strip_annotations<std::remove_cvref_t<T>>::type;

namespace reflection::detail {

// A field that is not annotated has no attributes.
template <class Field>
struct attribute_list {
    static constexpr std::array<hashed_string::hash_type, 0> IDS{};

    template <class A>
    [[nodiscard]] static constexpr std::optional<A> find() noexcept {
        return std::nullopt;
    }
};

// Declared is a template parameter, so a view returned by read() points to static storage.
template <auto Declared>
[[nodiscard]] constexpr auto read_declared() noexcept {
    if constexpr (requires { Declared.read(); }) {
        return Declared.read();
    } else {
        return Declared;
    }
}

template <class A, auto Declared>
constexpr void read_if_same(std::optional<A>& found) noexcept {
    if constexpr (std::same_as<attribute_of_t<decltype(Declared)>, A>) {
        found.emplace(read_declared<Declared>());
    }
}

template <class T, auto... Attrs>
struct attribute_list<annotated<T, Attrs...>> {
    static constexpr std::array<hashed_string::hash_type, sizeof...(Attrs)> IDS{
        attribute_id<attribute_of_t<decltype(Attrs)>>()...};

    template <class A>
    [[nodiscard]] static constexpr std::optional<A> find() noexcept {
        std::optional<A> found;
        (read_if_same<A, Attrs>(found), ...);
        return found;
    }
};

}// namespace reflection::detail

// The attribute A of a field type, else empty (B18). Unknown attributes are skipped (B19).
// Two types with one id are a collision (B20): each is found only by its own type.
template <reflection::attribute_type A, class Field>
[[nodiscard]] constexpr std::optional<A> attribute() noexcept {
    return reflection::detail::attribute_list<std::remove_cvref_t<Field>>::template find<A>();
}

template <reflection::attribute_type A, class Field>
    requires(!reflection::meta_object<Field>)
[[nodiscard]] constexpr std::optional<A> attribute(const Field&) noexcept {
    return attribute<A, Field>();
}

// Ids of all attributes of a field, known or not, in declaration order.
template <class Field>
[[nodiscard]] constexpr auto attribute_ids() noexcept {
    return reflection::detail::attribute_list<std::remove_cvref_t<Field>>::IDS;
}

template <class Field>
    requires(!reflection::meta_object<Field>)
[[nodiscard]] constexpr auto attribute_ids(const Field&) noexcept {
    return attribute_ids<Field>();
}

}// namespace arf
