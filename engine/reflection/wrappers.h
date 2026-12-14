#pragma once

#include "common/asset_id.h"
#include "common/handle.h"
#include "common/numtypes.h"
#include "reflection/containers.hpp"
#include "reflection/stable_id.h"

#include <entt/meta/factory.hpp>
#include <entt/meta/meta.hpp>

#include <optional>
#include <type_traits>

namespace arf {

enum class WrapperKind { None, Optional, Handle, AssetId };

// Run-time access to a wrapper value. Errors (conventions, 3): a value of another kind, or a
// write to a const value, is reported by check.
[[nodiscard]] WrapperKind wrapper_kind(const entt::meta_type& type);

// Optional: whether it holds a value.
[[nodiscard]] bool wrapper_has(entt::meta_any& wrapper);

// Optional: a reference to the held value; empty, and not reported, when there is none.
[[nodiscard]] entt::meta_any wrapper_value(entt::meta_any& wrapper);

// Handle: valid(). AssetId: the value is not 0.
[[nodiscard]] bool wrapper_valid(entt::meta_any& wrapper);

// AssetId: its value. Handle: index in the high 32 bits, generation in the low 32 bits.
[[nodiscard]] uint64_t wrapper_id(entt::meta_any& wrapper);

// Writes change the object that `wrapper` refers to; a copy of a value is changed alone.

// Optional: puts a default-constructed value in, replacing the old one, and returns a reference
// to it. The value type must have a default constructor.
entt::meta_any wrapper_emplace(entt::meta_any& wrapper);

// Optional: removes the value.
bool wrapper_reset(entt::meta_any& wrapper);

// AssetId only: a Handle is issued by its storage and is not written from outside.
bool wrapper_set_id(entt::meta_any& wrapper, uint64_t id);

namespace reflection {

namespace detail {

template <class T>
struct optional_of {};

template <class T>
struct optional_of<std::optional<T>> {
    using type = T;
};

template <class T>
inline constexpr bool IS_HANDLE = false;

template <class Tag>
inline constexpr bool IS_HANDLE<Handle<Tag>> = true;

template <WrapperKind KIND>
[[nodiscard]] WrapperKind kind_of() noexcept {
    return KIND;
}

template <class T>
[[nodiscard]] bool optional_has(const std::optional<T>& wrapper) noexcept {
    return wrapper.has_value();
}

template <class T>
[[nodiscard]] entt::meta_any optional_value(std::optional<T>& wrapper) {
    if (!wrapper) {
        return entt::meta_any{};
    }
    return entt::forward_as_meta(*wrapper);
}

template <class T>
[[nodiscard]] entt::meta_any optional_emplace(std::optional<T>& wrapper) {
    return entt::forward_as_meta(wrapper.emplace());
}

template <class T>
bool optional_reset(std::optional<T>& wrapper) noexcept {
    wrapper.reset();
    return true;
}

inline bool asset_id_set(AssetId& id, const uint64_t value) noexcept {
    id = AssetId{value};
    return true;
}

template <class H>
[[nodiscard]] uint64_t handle_id_of(const H& handle) noexcept {
    return (static_cast<uint64_t>(handle.index()) << 32) | handle.generation();
}

[[nodiscard]] inline bool asset_id_valid(const AssetId& id) noexcept {
    return id.value() != 0;
}

}// namespace detail

// Registers the wrappers inside T: T itself, or elements of a container or an optional.
// register_aggregate() calls it for every field; a class that registers itself calls it for its
// wrapper members.
template <class T>
void register_wrappers() {
    constexpr auto KIND_ID = static_stable_id("wrapper_kind");
    if constexpr (requires { typename detail::optional_of<T>::type; }) {
        using Value = typename detail::optional_of<T>::type;
        if constexpr (is_holdable<Value>()) {
            entt::meta_factory<T>{}
                .template func<&detail::kind_of<WrapperKind::Optional>>(KIND_ID)
                .template func<&detail::optional_has<Value>>(static_stable_id("has"))
                .template func<&detail::optional_value<Value>>(static_stable_id("value"))
                .template func<&detail::optional_reset<Value>>(static_stable_id("reset"));
            if constexpr (std::is_default_constructible_v<Value>) {
                entt::meta_factory<T>{}.template func<&detail::optional_emplace<Value>>(
                    static_stable_id("emplace"));
            }
            register_wrappers<Value>();
        }
    } else if constexpr (detail::IS_HANDLE<T>) {
        entt::meta_factory<T>{}
            .template func<&detail::kind_of<WrapperKind::Handle>>(KIND_ID)
            .template func<&T::valid>(static_stable_id("valid"))
            .template func<&detail::handle_id_of<T>>(static_stable_id("id"));
    } else if constexpr (std::is_same_v<T, AssetId>) {
        entt::meta_factory<T>{}
            .template func<&detail::kind_of<WrapperKind::AssetId>>(KIND_ID)
            .template func<&detail::asset_id_valid>(static_stable_id("valid"))
            .template func<&AssetId::value>(static_stable_id("id"))
            .template func<&detail::asset_id_set>(static_stable_id("set_id"));
    } else if constexpr (requires { typename T::first_type; typename T::second_type; }) {
        register_wrappers<std::remove_const_t<typename T::first_type>>();
        register_wrappers<typename T::second_type>();
    } else if constexpr (container_like<T>) {
        if constexpr (!std::is_same_v<typename T::value_type, T>) {
            register_wrappers<std::remove_const_t<typename T::value_type>>();
        }
    }
}

}// namespace reflection
}// namespace arf
