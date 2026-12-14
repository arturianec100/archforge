#include "reflection/wrappers.h"

#include "logging/check.h"

namespace arf {

namespace {

// Calls a function registered by register_wrappers() and returns its result.
template <class Result>
Result call_wrapper(entt::meta_any& wrapper, const hashed_string::hash_type function) {
    const entt::meta_any result =
        wrapper ? wrapper.invoke(function) : entt::meta_any{};
    const Result* value = result ? result.template try_cast<const Result>() : nullptr;
    if (!ARF_CHECK(value != nullptr, "the value is not a wrapper of the needed kind")) {
        return Result{};
    }
    return *value;
}

bool is_done(const entt::meta_any& result) {
    const bool* done = result ? result.try_cast<const bool>() : nullptr;
    return done != nullptr && *done;
}

}// namespace

WrapperKind wrapper_kind(const entt::meta_type& type) {
    if (!type) {
        return WrapperKind::None;
    }
    const entt::meta_func function = type.func(static_stable_id("wrapper_kind"));
    if (!function) {
        return WrapperKind::None;
    }
    const entt::meta_any result = function.invoke({});
    const WrapperKind* kind = result.try_cast<const WrapperKind>();
    return kind != nullptr ? *kind : WrapperKind::None;
}

bool wrapper_has(entt::meta_any& wrapper) {
    return call_wrapper<bool>(wrapper, static_stable_id("has"));
}

entt::meta_any wrapper_value(entt::meta_any& wrapper) {
    const bool is_optional = wrapper && wrapper_kind(wrapper.type()) == WrapperKind::Optional;
    if (!ARF_CHECK(is_optional, "the value is not an optional")) {
        return entt::meta_any{};
    }
    return wrapper.invoke(static_stable_id("value"));
}

bool wrapper_valid(entt::meta_any& wrapper) {
    return call_wrapper<bool>(wrapper, static_stable_id("valid"));
}

uint64_t wrapper_id(entt::meta_any& wrapper) {
    return call_wrapper<uint64_t>(wrapper, static_stable_id("id"));
}

entt::meta_any wrapper_emplace(entt::meta_any& wrapper) {
    entt::meta_any value =
        wrapper ? wrapper.invoke(static_stable_id("emplace")) : entt::meta_any{};
    if (!ARF_CHECK(static_cast<bool>(value), "cannot emplace a value into this")) {
        return entt::meta_any{};
    }
    return value;
}

bool wrapper_reset(entt::meta_any& wrapper) {
    const bool done = wrapper && is_done(wrapper.invoke(static_stable_id("reset")));
    return ARF_CHECK(done, "cannot reset this value");
}

bool wrapper_set_id(entt::meta_any& wrapper, const uint64_t id) {
    const bool done = wrapper && is_done(wrapper.invoke(static_stable_id("set_id"), id));
    return ARF_CHECK(done, "cannot set the id of this value");
}

}// namespace arf
