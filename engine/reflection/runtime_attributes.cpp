#include "reflection/runtime_attributes.h"

#include "logging/check.h"

#include <utility>
#include <vector>

namespace arf::reflection {

namespace {

struct IdOwner {
    hashed_string::hash_type id = INVALID_STABLE_ID;
    entt::id_type type = 0;
};

// Written only by registration (main thread, startup).
std::vector<IdOwner>& id_owners() {
    static std::vector<IdOwner> owners;
    return owners;
}

}// namespace

void AttributeSet::add(const hashed_string::hash_type id, entt::any value) {
    items_.push_back(RuntimeAttribute{id, std::move(value)});
}

namespace detail {

void claim_attribute_id(const hashed_string::hash_type id, const entt::type_info& type) {
    for (const IdOwner& owner : id_owners()) {
        if (owner.id == id) {
            static_cast<void>(
                ARF_CHECK(owner.type == type.hash(), "two attribute types have the same id"));
            return;
        }
    }
    id_owners().push_back(IdOwner{id, type.hash()});
}

}// namespace detail
}// namespace arf::reflection
