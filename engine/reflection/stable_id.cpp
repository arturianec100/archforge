#include "reflection/stable_id.h"

#include "logging/check.h"

namespace arf {

hashed_string::hash_type stable_id(const std::string_view name) {
    if (!ARF_CHECK(reflection::detail::is_ascii(name), "a stable name must be ASCII")) {
        return INVALID_STABLE_ID;
    }
    return reflection::detail::hash_name(name);
}

}// namespace arf
