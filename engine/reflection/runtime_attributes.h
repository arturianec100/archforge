#pragma once

#include "common/numtypes.h"
#include "reflection/annotated.hpp"

#include <entt/core/any.hpp>
#include <entt/core/type_info.hpp>
#include <entt/meta/meta.hpp>

#include <optional>
#include <utility>
#include <vector>

namespace arf {

namespace reflection {

struct RuntimeAttribute {
    hashed_string::hash_type id = INVALID_STABLE_ID;
    entt::any value;
};

// Attributes of one meta object, stored as its entt custom data. entt keeps one custom object per
// meta object, so all attributes of the object are in one set. Built at startup, then only read.
class AttributeSet {
public:
    [[nodiscard]] const std::vector<RuntimeAttribute>& items() const noexcept {
        return items_;
    }

    void add(hashed_string::hash_type id, entt::any value);

private:
    std::vector<RuntimeAttribute> items_;
};

namespace detail {

// Errors (conventions, 3): two attribute types with one id are reported by check (B20).
void claim_attribute_id(hashed_string::hash_type id, const entt::type_info& type);

template <auto Declared>
void add_declared(AttributeSet& set) {
    using A = attribute_of_t<decltype(Declared)>;
    claim_attribute_id(attribute_id<A>(), entt::type_id<A>());
    set.add(attribute_id<A>(), entt::any{std::in_place_type<A>, read_declared<Declared>()});
}

}// namespace detail
}// namespace reflection

// For classes that register themselves, in their .cpp, on the main thread at startup:
//   .data<&Door::angle_>(static_stable_id("angle"), "angle")
//   .custom<reflection::AttributeSet>(make_attributes<range(0, 90), unit("deg")>())
template <auto... Declared>
[[nodiscard]] reflection::AttributeSet make_attributes() {
    reflection::AttributeSet set;
    (reflection::detail::add_declared<Declared>(set), ...);
    return set;
}

// The attribute A of a meta type, data or func, else empty (B18). Unknown ids are ignored (B19).
template <reflection::attribute_type A, reflection::meta_object Object>
[[nodiscard]] std::optional<A> attribute(const Object& object) {
    if (!object) {
        return std::nullopt;
    }
    const reflection::AttributeSet* set = object.custom();
    if (set == nullptr) {
        return std::nullopt;
    }
    for (const reflection::RuntimeAttribute& item : set->items()) {
        if (item.id == attribute_id<A>()) {
            if (const A* found = entt::any_cast<A>(&item.value)) {
                return *found;
            }
        }
    }
    return std::nullopt;
}

// Ids of all attributes, known or not, in declaration order.
template <reflection::meta_object Object>
[[nodiscard]] std::vector<hashed_string::hash_type> attribute_ids(const Object& object) {
    std::vector<hashed_string::hash_type> ids;
    if (!object) {
        return ids;
    }
    if (const reflection::AttributeSet* set = object.custom()) {
        for (const reflection::RuntimeAttribute& item : set->items()) {
            ids.push_back(item.id);
        }
    }
    return ids;
}

}// namespace arf
