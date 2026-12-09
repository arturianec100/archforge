#pragma once

#include "clock/duration.h"

#include <memory>

namespace arf {

class Clock {
public:
    Clock();
    Clock(Clock& parent, bool follows_pause);
    Clock(const Clock&) = delete;
    Clock& operator=(const Clock&) = delete;
    Clock(Clock&&) = delete;
    Clock& operator=(Clock&&) = delete;
    ~Clock();

    // Invalid scale is a contract violation: logs and keeps the existing scale.
    float scale() const;
    void set_scale(float value);
    duration dt() const;
    duration now() const;
    // A non-negative delta is required. Contract violations log and leave dt at zero.
    void advance(duration real_dt);

private:
    bool root_ = false;
    bool follows_pause_ = false;
    Clock* parent_ = nullptr;
    float scale_ = 1.0F;
    duration dt_{};
    duration now_{};
    double remainder_ = 0.0;
    std::shared_ptr<const int> lifetime_;
    std::weak_ptr<const int> parent_lifetime_;
};

}// namespace arf

namespace arf::clock {

Clock& real_clock();
Clock& simulation_clock();
Clock& presentation_clock();

duration monotonic_now();
time_point time_now();

}// namespace arf::clock
