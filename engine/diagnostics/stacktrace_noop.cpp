#include "diagnostics/stacktrace.h"

#ifdef ARF_STACKTRACE_BACKEND_NOOP

namespace arf::diagnostics {

// B3: there is no stack to read on this backend.
std::string stacktrace() {
    return {};
}

}// namespace arf::diagnostics

#endif
