#pragma once

#include "common/numtypes.h"

#include <chrono>

namespace arf {

using duration = std::chrono::duration<int64_t, std::nano>;
using time_point = std::chrono::system_clock::time_point;

}// namespace arf
