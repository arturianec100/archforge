#include "clock/clock.h"

#include "clock/pause.h"
#include "logging/logging.h"

#include <cmath>
#include <limits>

namespace arf {
namespace {

duration saturating_add(duration left, duration right) {
    using rep = duration::rep;
    const rep maximum = std::numeric_limits<rep>::max();
    const rep minimum = std::numeric_limits<rep>::min();
    if (right.count() > 0 && left.count() > maximum - right.count()) {
        return duration{maximum};
    }
    if (right.count() < 0 && left.count() < minimum - right.count()) {
        return duration{minimum};
    }
    return left + right;
}

}// namespace

Clock::Clock() : root_(true), lifetime_(std::make_shared<const int>(0)) {
}

Clock::Clock(Clock& parent, bool follows_pause)
    : follows_pause_(follows_pause), parent_(&parent), lifetime_(std::make_shared<const int>(0)),
      parent_lifetime_(parent.lifetime_) {
}

Clock::~Clock() {
    if (!root_) {
        ARF_CHECK(!parent_lifetime_.expired(), "clock child outlived its parent");
    }
}

float Clock::scale() const {
    return scale_;
}

void Clock::set_scale(float value) {
    if (!ARF_CHECK(value >= 0.0F && !std::isnan(value), "clock scale must be non-negative")) {
        return;
    }
    scale_ = value;
}

duration Clock::dt() const {
    return dt_;
}

duration Clock::now() const {
    return now_;
}

void Clock::advance(duration real_dt) {
    const double effective_scale =
        follows_pause_ && clock::detail::pause_stops_simulation(clock::pause_mask()) ? 0.0
                                                                                    : scale_;
    if (effective_scale == 0.0) {
        dt_ = duration{};
        return;
    }

    if (!ARF_CHECK(!parent_lifetime_.expired() || root_,
                   "clock parent must outlive the child")) {
        dt_ = duration{};
        return;
    }
    if (!ARF_CHECK(real_dt.count() >= 0, "clock delta must be non-negative")) {
        dt_ = duration{};
        return;
    }
    if (std::isinf(effective_scale)) {
        dt_ = real_dt.count() == 0
                  ? duration{}
                  : duration{std::numeric_limits<duration::rep>::max()};
        remainder_ = 0.0;
        now_ = saturating_add(now_, dt_);
        return;
    }
    const double exact = static_cast<double>(real_dt.count()) * effective_scale + remainder_;
    const double maximum = static_cast<double>(std::numeric_limits<duration::rep>::max());
    if (exact >= maximum) {
        dt_ = duration{std::numeric_limits<duration::rep>::max()};
        remainder_ = 0.0;
    } else {
        const double whole = std::floor(exact);
        dt_ = duration{static_cast<duration::rep>(whole)};
        remainder_ = exact - whole;
    }
    now_ = saturating_add(now_, dt_);
}

}// namespace arf

namespace arf::clock {
namespace {

const std::chrono::steady_clock::time_point MONOTONIC_START =
    std::chrono::steady_clock::now();

}// namespace

Clock& real_clock() {
    static Clock instance;
    return instance;
}

Clock& simulation_clock() {
    static Clock instance(real_clock(), true);
    return instance;
}

Clock& presentation_clock() {
    static Clock instance(real_clock(), false);
    return instance;
}

duration monotonic_now() {
    return std::chrono::duration_cast<duration>(std::chrono::steady_clock::now() -
                                                 MONOTONIC_START);
}

time_point time_now() {
    return std::chrono::system_clock::now();
}

}// namespace arf::clock
