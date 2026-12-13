#include "counter.h"

namespace arf::reflection_spike {

void Counter::increment(int step) {
    count_ += step;
    if (count_ < 0) {
        count_ = 0;
    }
}

void Counter::reset() {
    count_ = 0;
}

int Counter::value() const {
    return count_;
}

int Counter::value(int scale) const {
    return count_ * scale;
}

}// namespace arf::reflection_spike
