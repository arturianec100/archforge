#pragma once

#include "common/handle.h"
#include "common/numtypes.h"

#include <cstdint>
#include <functional>
#include <type_traits>

namespace arf::clock {

enum class PauseReason : std::uint32_t {
    UserMenu = 1U << 0,
    ExternalAdBreak = 1U << 1,
    PlatformBackground = 1U << 2,
    RenderContextLost = 1U << 3,
    RenderContextRestoring = 1U << 4,
    AuthoritativeMatchPause = 1U << 5,
    AssetLoading = 1U << 6,
    EditorSingleStep = 1U << 7
};

using PauseMask = std::underlying_type_t<PauseReason>;

struct PauseSubscriptionTag;

// Invokes callbacks synchronously on each actual mask change, in registration order.
void pause_set(PauseReason reason, bool paused);
PauseMask pause_mask();
// The callback must be non-empty and must not throw; invalid input is checked and ignored.
Handle<PauseSubscriptionTag> subscribe_pause(std::function<void(PauseMask, PauseMask)> fn);
void unsubscribe_pause(Handle<PauseSubscriptionTag> handle);

namespace detail {

bool pause_stops_simulation(PauseMask mask);

}// namespace detail

}// namespace arf::clock
