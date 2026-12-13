#include "clock/clock.h"
#include "clock/pause.h"

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

using arf::clock::PauseReason;

constexpr std::array<PauseReason, 8> PAUSE_REASONS = {PauseReason::UserMenu,
                                                      PauseReason::ExternalAdBreak,
                                                      PauseReason::PlatformBackground,
                                                      PauseReason::RenderContextLost,
                                                      PauseReason::RenderContextRestoring,
                                                      PauseReason::AuthoritativeMatchPause,
                                                      PauseReason::AssetLoading,
                                                      PauseReason::EditorSingleStep};

static_assert(sizeof(arf::duration) == sizeof(std::int64_t));
static_assert(std::is_same_v<arf::duration::rep, std::int64_t>);
static_assert(std::is_same_v<arf::duration::period, std::nano>);
static_assert(std::is_same_v<decltype(arf::clock::time_now()), arf::time_point>);
static_assert(static_cast<std::uint32_t>(PauseReason::UserMenu) == (1U << 0));
static_assert(static_cast<std::uint32_t>(PauseReason::ExternalAdBreak) == (1U << 1));
static_assert(static_cast<std::uint32_t>(PauseReason::PlatformBackground) == (1U << 2));
static_assert(static_cast<std::uint32_t>(PauseReason::RenderContextLost) == (1U << 3));
static_assert(static_cast<std::uint32_t>(PauseReason::RenderContextRestoring) == (1U << 4));
static_assert(static_cast<std::uint32_t>(PauseReason::AuthoritativeMatchPause) == (1U << 5));
static_assert(static_cast<std::uint32_t>(PauseReason::AssetLoading) == (1U << 6));
static_assert(static_cast<std::uint32_t>(PauseReason::EditorSingleStep) == (1U << 7));

}// namespace

TEST_CASE("clock: child scale and fractional nanoseconds are carried (B13)") {
    arf::Clock parent;
    arf::Clock child(parent, false);
    child.set_scale(0.5F);

    parent.advance(arf::duration{4});
    child.advance(parent.dt());
    CHECK(child.dt() == arf::duration{2});

    arf::Clock fractional_parent;
    arf::Clock fractional_child(fractional_parent, false);
    fractional_child.set_scale(1.0F / 3.0F);
    fractional_parent.advance(arf::duration{1});
    fractional_child.advance(fractional_parent.dt());
    CHECK(fractional_child.dt() == arf::duration{0});

    for (int index = 0; index < 9; ++index) {
        fractional_parent.advance(arf::duration{1});
        fractional_child.advance(fractional_parent.dt());
    }
    CHECK(fractional_child.now() == arf::duration{3});
}

TEST_CASE("clock: root advances real delta and zero scale freezes time (B1, B4)") {
    arf::Clock root;
    root.advance(arf::duration{12});
    CHECK(root.dt() == arf::duration{12});
    CHECK(root.now() == arf::duration{12});

    root.set_scale(0.0F);
    root.advance(arf::duration{5});
    CHECK(root.dt() == arf::duration{0});
    CHECK(root.now() == arf::duration{12});
}

TEST_CASE("clock: each pause reason stops simulation-following clocks (B8, B9)") {
    arf::Clock parent;
    arf::Clock simulation(parent, true);
    arf::Clock presentation(parent, false);
    simulation.set_scale(0.5F);
    presentation.set_scale(0.5F);

    for (const PauseReason reason : PAUSE_REASONS) {
        arf::clock::pause_set(reason, true);
        parent.advance(arf::duration{2});
        simulation.advance(parent.dt());
        presentation.advance(parent.dt());
        CHECK(simulation.dt() == arf::duration{0});
        CHECK(presentation.dt() == arf::duration{1});
        arf::clock::pause_set(reason, false);
    }

    parent.advance(arf::duration{2});
    simulation.advance(parent.dt());
    CHECK(simulation.dt() == arf::duration{1});
}

TEST_CASE("clock: scale changes while paused apply after pause clears (B16)") {
    arf::Clock parent;
    arf::Clock simulation(parent, true);
    arf::clock::pause_set(PauseReason::UserMenu, true);
    simulation.set_scale(0.25F);

    parent.advance(arf::duration{4});
    simulation.advance(parent.dt());
    CHECK(simulation.dt() == arf::duration{0});

    arf::clock::pause_set(PauseReason::UserMenu, false);
    parent.advance(arf::duration{4});
    simulation.advance(parent.dt());
    CHECK(simulation.dt() == arf::duration{1});
    simulation.set_scale(1.0F);
}

TEST_CASE("clock: pause subscribers get changes in registration order (B7, B10)") {
    using arf::clock::PauseMask;
    std::vector<std::pair<PauseMask, PauseMask>> first_calls;
    std::vector<std::pair<PauseMask, PauseMask>> second_calls;
    arf::clock::pause_set(PauseReason::UserMenu, false);
    const auto first = arf::clock::subscribe_pause([&](PauseMask old_mask, PauseMask new_mask) {
        first_calls.emplace_back(old_mask, new_mask);
    });
    const auto second = arf::clock::subscribe_pause([&](PauseMask old_mask, PauseMask new_mask) {
        second_calls.emplace_back(old_mask, new_mask);
    });

    arf::clock::pause_set(PauseReason::UserMenu, true);
    arf::clock::pause_set(PauseReason::UserMenu, true);
    const PauseMask paused = static_cast<PauseMask>(PauseReason::UserMenu);
    CHECK((first_calls == std::vector<std::pair<PauseMask, PauseMask>>{{0, paused}}));
    CHECK(second_calls == first_calls);

    arf::clock::pause_set(PauseReason::UserMenu, false);
    REQUIRE(first_calls.size() == 2);
    CHECK((first_calls[1] == std::pair<PauseMask, PauseMask>{paused, 0}));
    CHECK(second_calls == first_calls);
    arf::clock::unsubscribe_pause(first);
    arf::clock::unsubscribe_pause(second);
}

TEST_CASE("clock: invalid scales leave the set scale unchanged (B5)") {
    arf::Clock clock;
    clock.set_scale(0.5F);
    clock.set_scale(-1.0F);
    CHECK(clock.scale() == 0.5F);
    clock.set_scale(std::numeric_limits<float>::quiet_NaN());
    CHECK(clock.scale() == 0.5F);
}

TEST_CASE("clock: monotonic time does not decrease (B2)") {
    arf::duration previous = arf::clock::monotonic_now();
    for (int index = 0; index < 1000; ++index) {
        const arf::duration current = arf::clock::monotonic_now();
        CHECK(current >= previous);
        previous = current;
    }
}
