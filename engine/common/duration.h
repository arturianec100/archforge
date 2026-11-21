#pragma once

#include <chrono>
#include <cstdint>

namespace arf {

// The one time-span type of all APIs: int64 nanoseconds, about 292 years each way (B8).
using Duration = std::chrono::duration<std::int64_t, std::nano>;

}// namespace arf
