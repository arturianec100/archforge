#include "reflection/path_access.h"

#include "logging/check.h"

#include <entt/meta/container.hpp>

#include <span>
#include <utility>

namespace arf {

namespace {

struct Outcome {
    bool ok = false;
    bool modified = false;
};

// entt takes call arguments only as a pack, so the run-time count is matched here.
template <size_t COUNT = 0>
entt::meta_any invoke_function(const entt::meta_type& type,
                               const hashed_string::hash_type id,
                               entt::meta_any& instance,
                               const std::span<entt::meta_any> args) {
    if (args.size() == COUNT) {
        return [&]<size_t... INDEX>(std::index_sequence<INDEX...>) {
            return type.invoke(id, instance, args[INDEX].as_ref()...);
        }(std::make_index_sequence<COUNT>{});
    }
    if constexpr (COUNT < MAX_CALL_ARGUMENTS) {
        return invoke_function<COUNT + 1>(type, id, instance, args);
    } else {
        return entt::meta_any{};
    }
}

// Replaces an element that the container gives only by value (std::vector<bool>).
bool replace_element(entt::meta_sequence_container& container,
                     const size_t index,
                     entt::meta_any value) {
    if (!value.allow_cast(container.value_type())) {
        return false;
    }
    auto position = container.begin();
    for (size_t step = 0; step < index; ++step) {
        ++position;
    }
    position = container.erase(position);
    return position && static_cast<bool>(container.insert(position, std::move(value)));
}

// Goes down the segments and runs the action on the last value. A part held by value is written
// back after a change. A result that points into such a part becomes a copy before the part dies.
template <class Action>
Outcome walk(entt::meta_any& current,
             const std::span<const PathSegment> segments,
             entt::meta_any& result,
             Action& action) {
    if (segments.empty()) {
        return action(current, result);
    }

    const PathSegment& segment = segments.front();
    entt::meta_data data;
    entt::meta_sequence_container container;
    entt::meta_any child;
    if (segment.kind == PathSegment::Kind::Name) {
        data = current.type().data(segment.id);
        if (data) {
            child = data.get(current);
        }
    } else {
        container = current.as_sequence_container();
        if (container && segment.index < container.size()) {
            child = container[segment.index];
        }
    }
    if (!child) {
        return Outcome{};
    }

    const bool is_copy = child.base().owner();
    Outcome outcome = walk(child, segments.subspan(1), result, action);
    if (!is_copy) {
        return outcome;
    }

    const entt::any_policy policy = result.base().policy();
    if (policy == entt::any_policy::ref || policy == entt::any_policy::cref) {
        entt::meta_any copy = result;
        outcome.ok = outcome.ok && static_cast<bool>(copy);
        result = std::move(copy);
    }
    if (outcome.ok && outcome.modified) {
        outcome.ok = segment.kind == PathSegment::Kind::Name
                         ? data.set(current, std::move(child))
                         : replace_element(container, segment.index, std::move(child));
    }
    return outcome;
}

template <class Action>
bool visit(entt::meta_handle& root,
           const std::span<const PathSegment> segments,
           entt::meta_any& result,
           Action action) {
    entt::meta_any current = root->as_ref();
    return current && walk(current, segments, result, action).ok;
}

}// namespace

entt::meta_any get_by_path(entt::meta_handle root, const PropertyPath& path) {
    entt::meta_any result;
    const bool found = visit(
        root, path.segments(), result, [](entt::meta_any& value, entt::meta_any& out) {
            out = value.as_ref();
            return Outcome{static_cast<bool>(out), false};
        });
    if (!ARF_CHECK(found, "cannot get '{}'", path.text())) {
        return entt::meta_any{};
    }
    return result;
}

bool set_by_path(entt::meta_handle root, const PropertyPath& path, entt::meta_any value) {
    const std::span<const PathSegment> segments{path.segments()};
    const PathSegment& last = segments.back();
    entt::meta_any result;
    const bool done = visit(
        root,
        segments.first(segments.size() - 1),
        result,
        [&](entt::meta_any& parent, entt::meta_any&) {
            bool is_set = false;
            if (last.kind == PathSegment::Kind::Name) {
                const entt::meta_data data = parent.type().data(last.id);
                is_set = data && data.set(parent, std::move(value));
            } else {
                auto container = parent.as_sequence_container();
                if (container && last.index < container.size()) {
                    entt::meta_any element = container[last.index];
                    if (element.base().owner()) {
                        is_set = replace_element(container, last.index, std::move(value));
                    } else {
                        is_set = value.allow_cast(element.type()) &&
                                 element.assign(std::move(value));
                    }
                }
            }
            return Outcome{is_set, is_set};
        });
    return ARF_CHECK(done, "cannot set '{}'", path.text());
}

entt::meta_any call_by_path(entt::meta_handle root,
                            const PropertyPath& path,
                            const std::span<entt::meta_any> args) {
    const std::span<const PathSegment> segments{path.segments()};
    const PathSegment& last = segments.back();
    entt::meta_any result;
    const bool done = visit(
        root,
        segments.first(segments.size() - 1),
        result,
        [&](entt::meta_any& parent, entt::meta_any& out) {
            const entt::meta_type type = parent.type();
            if (last.kind != PathSegment::Kind::Name || !type.func(last.id)) {
                return Outcome{};
            }
            bool changes = false;
            for (entt::meta_func function = type.func(last.id); function;
                 function = function.next()) {
                changes = changes || !function.is_const();
            }
            out = invoke_function(type, last.id, parent, args);
            return Outcome{static_cast<bool>(out), changes};
        });
    if (!ARF_CHECK(done, "cannot call '{}'", path.text())) {
        return entt::meta_any{};
    }
    return result;
}

entt::meta_any checked_get(entt::meta_handle root, const hashed_string::hash_type data) {
    entt::meta_any object = root->as_ref();
    const entt::meta_data member = object ? object.type().data(data) : entt::meta_data{};
    entt::meta_any result = member ? member.get(object) : entt::meta_any{};
    if (!ARF_CHECK(static_cast<bool>(result), "cannot get data {}", data)) {
        return entt::meta_any{};
    }
    return result;
}

bool checked_set(entt::meta_handle root,
                 const hashed_string::hash_type data,
                 entt::meta_any value) {
    entt::meta_any object = root->as_ref();
    const entt::meta_data member = object ? object.type().data(data) : entt::meta_data{};
    const bool done = member && member.set(object, std::move(value));
    return ARF_CHECK(done, "cannot set data {}", data);
}

entt::meta_any checked_call(entt::meta_handle root,
                            const hashed_string::hash_type function,
                            const std::span<entt::meta_any> args) {
    entt::meta_any object = root->as_ref();
    entt::meta_any result =
        object ? invoke_function(object.type(), function, object, args) : entt::meta_any{};
    if (!ARF_CHECK(static_cast<bool>(result), "cannot call function {}", function)) {
        return entt::meta_any{};
    }
    return result;
}

}// namespace arf
