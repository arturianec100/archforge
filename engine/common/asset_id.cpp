#include "common/asset_id.h"

#include "clock/clock.h"

#include <chrono>
#include <cstdint>
#include <random>

namespace arf {
namespace {

constexpr uint32_t COUNTER_BITS = 20;
constexpr uint32_t COUNTER_LIMIT = uint32_t{1} << COUNTER_BITS;

struct AssetIdState {
    uint32_t seconds = 0;
    uint32_t next_counter = 0;
    uint32_t generated_in_second = COUNTER_LIMIT;
    bool initialized = false;
};

AssetIdState state;

uint32_t unix_seconds() {
    const auto elapsed = clock::time_now().time_since_epoch();
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(elapsed).count();
    return static_cast<uint32_t>(seconds);
}

uint32_t random_counter() {
    std::random_device source;
    std::uniform_int_distribution<uint32_t> distribution(0, COUNTER_LIMIT - 1);
    return distribution(source);
}

void start_second(uint32_t seconds) {
    state.seconds = seconds;
    state.next_counter = random_counter();
    state.generated_in_second = 0;
}

}// namespace

AssetId AssetId::generate() {
    const uint32_t now = unix_seconds();
    if (!state.initialized) {
        start_second(now);
        state.initialized = true;
    } else if (now > state.seconds) {
        start_second(now);
    }

    if (state.generated_in_second == COUNTER_LIMIT) {
        return AssetId{};
    }

    const uint64_t value = (static_cast<uint64_t>(state.seconds) << (COUNTER_BITS + 1)) |
                           (static_cast<uint64_t>(state.next_counter) << 1);
    state.next_counter = (state.next_counter + 1) % COUNTER_LIMIT;
    ++state.generated_in_second;
    return AssetId{value};
}

}// namespace arf
