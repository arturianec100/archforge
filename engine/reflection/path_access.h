#pragma once

#include "common/numtypes.h"
#include "reflection/property_path.h"

#include <entt/meta/meta.hpp>

#include <span>

namespace arf {

// Access by path through entt::meta. The root is an object or a meta_any with one.
// A part that a getter returns by value is changed and then written back with its setter.
// A sequence container is indexed; a map is not.
// Errors (conventions, 3): an unknown path, a wrong argument count or a wrong type is reported by
// check and gives empty or false (B7). The setter is called as is (B12).

inline constexpr size_t MAX_CALL_ARGUMENTS = 8;

// A reference to the value, or a copy when a part of the path is returned by value.
[[nodiscard]] entt::meta_any get_by_path(entt::meta_handle root, const PropertyPath& path);

bool set_by_path(entt::meta_handle root, const PropertyPath& path, entt::meta_any value);

// The last name of the path is a function. A void function gives a non-empty void value.
// Arguments are passed by reference, at most MAX_CALL_ARGUMENTS.
entt::meta_any call_by_path(entt::meta_handle root,
                            const PropertyPath& path,
                            std::span<entt::meta_any> args = {});

// The same without a path: one data member or function of the root, by its stable id.

// A reference to the value, or a copy when the getter returns by value.
[[nodiscard]] entt::meta_any checked_get(entt::meta_handle root, hashed_string::hash_type data);

bool checked_set(entt::meta_handle root, hashed_string::hash_type data, entt::meta_any value);

entt::meta_any checked_call(entt::meta_handle root,
                            hashed_string::hash_type function,
                            std::span<entt::meta_any> args = {});

}// namespace arf
