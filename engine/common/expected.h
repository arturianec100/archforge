#pragma once

#include <tl/expected.hpp>// verify: include path, build with -fno-exceptions

namespace arf {

// Code uses only these names, never tl:: directly (ADR-005).
using tl::expected;
using tl::make_unexpected;
using tl::unexpected;

}// namespace arf
