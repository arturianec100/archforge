#pragma once

#include <string>

namespace arf::diagnostics {

// Returns the current stack as text. Empty with the noop backend (B3). The text format
// is not fixed (B8); callers only store or forward it. Never throws, traps or terminates
// the program (B7): an unresolved frame is written as its address.
std::string stacktrace();

}// namespace arf::diagnostics
