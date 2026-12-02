#include "clock/pause.h"

#include "logging/logging.h"

#include <algorithm>
#include <iterator>
#include <limits>
#include <ranges>
#include <utility>
#include <vector>

namespace arf::clock {
namespace {

constexpr PauseMask SIMULATION_PAUSE_MASK =
    static_cast<PauseMask>(PauseReason::UserMenu) |
    static_cast<PauseMask>(PauseReason::ExternalAdBreak) |
    static_cast<PauseMask>(PauseReason::PlatformBackground) |
    static_cast<PauseMask>(PauseReason::RenderContextLost) |
    static_cast<PauseMask>(PauseReason::RenderContextRestoring) |
    static_cast<PauseMask>(PauseReason::AuthoritativeMatchPause) |
    static_cast<PauseMask>(PauseReason::AssetLoading) |
    static_cast<PauseMask>(PauseReason::EditorSingleStep);

struct Subscription {
    Handle<PauseSubscriptionTag> handle;
    std::function<void(PauseMask, PauseMask)> fn;
    bool active = true;
};

PauseMask current_mask{};
std::vector<Subscription> subscriptions;

}// namespace

void pause_set(PauseReason reason, bool paused) {
    const PauseMask bit = static_cast<PauseMask>(reason);
    if (!ARF_CHECK(bit != 0 && (bit & static_cast<PauseMask>(bit - 1)) == 0,
                   "pause reason must contain one bit")) {
        return;
    }
    const bool known_reason = (bit & SIMULATION_PAUSE_MASK) != 0;
    if (!ARF_CHECK(known_reason, "unknown pause reason")) {
        return;
    }
    const PauseMask old_mask = current_mask;
    if (paused) {
        current_mask |= bit;
    } else {
        current_mask &= static_cast<PauseMask>(~bit);
    }
    if (current_mask == old_mask) {
        return;
    }
    const PauseMask new_mask = current_mask;

    std::vector<Subscription> registered;
    registered.reserve(subscriptions.size());
    std::ranges::copy_if(subscriptions, std::back_inserter(registered),
                        &Subscription::active);
    for (const auto& subscription : registered) {
        subscription.fn(old_mask, new_mask);
    }
}

PauseMask pause_mask() {
    return current_mask;
}

Handle<PauseSubscriptionTag> subscribe_pause(std::function<void(PauseMask, PauseMask)> fn) {
    if (!ARF_CHECK(static_cast<bool>(fn), "pause subscriber must not be empty")) {
        return {};
    }
    const auto max_index =
        static_cast<std::size_t>(std::numeric_limits<Handle<PauseSubscriptionTag>::Index>::max());
    if (!ARF_CHECK(subscriptions.size() < max_index, "pause subscription handles exhausted")) {
        return {};
    }
    const auto index = static_cast<Handle<PauseSubscriptionTag>::Index>(subscriptions.size() + 1);
    const Handle<PauseSubscriptionTag> handle{index, 1};
    subscriptions.push_back(Subscription{handle, std::move(fn), true});
    return handle;
}

void unsubscribe_pause(Handle<PauseSubscriptionTag> handle) {
    if (!ARF_CHECK(handle.valid(), "pause subscription handle must be valid")) {
        return;
    }
    for (Subscription& subscription : subscriptions) {
        if (subscription.handle == handle) {
            subscription.active = false;
            return;
        }
    }
}

namespace detail {

bool pause_stops_simulation(PauseMask mask) {
    return (mask & SIMULATION_PAUSE_MASK) != 0;
}

}// namespace detail

}// namespace arf::clock
