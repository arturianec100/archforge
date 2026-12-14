#pragma once

#include <entt/core/type_traits.hpp>
#include <entt/meta/container.hpp>

#include <type_traits>

namespace arf::reflection {

// std and boost containers, flat_map and unordered_flat_map included, are detected by entt itself.
// A new container kind needs one specialization of entt::meta_sequence_container_traits or
// entt::meta_associative_container_traits.

// A type that looks like a container. Strings are values, not containers.
template <class T>
concept container_like = requires(T& value) {
    typename T::value_type;
    value.begin();
    value.end();
} && !requires(T& value) { value.substr(); };

template <class T>
concept has_container_trait = entt::is_complete_v<entt::meta_sequence_container_traits<T>> ||
                              entt::is_complete_v<entt::meta_associative_container_traits<T>>;

// std::vector and maps claim to be copyable even when their elements are not, so the elements
// are checked too.
template <class T>
[[nodiscard]] consteval bool is_deeply_copyable() {
    if constexpr (!std::is_copy_constructible_v<T>) {
        return false;
    } else if constexpr (requires { typename T::first_type; typename T::second_type; }) {
        return is_deeply_copyable<std::remove_const_t<typename T::first_type>>() &&
               is_deeply_copyable<typename T::second_type>();
    } else if constexpr (requires { typename T::value_type; }) {
        if constexpr (std::is_same_v<typename T::value_type, T>) {
            return true;
        } else {
            return is_deeply_copyable<std::remove_const_t<typename T::value_type>>();
        }
    } else {
        return true;
    }
}

// entt instantiates the copy of every type that claims to be copyable, so a type that claims it
// falsely does not compile in entt::meta. A type that declares itself move-only is fine.
template <class T>
[[nodiscard]] consteval bool is_holdable() {
    return !std::is_copy_constructible_v<T> || is_deeply_copyable<T>();
}

}// namespace arf::reflection
