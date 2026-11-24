#include "diagnostics/stacktrace.h"

#ifdef ARF_STACKTRACE_BACKEND_BOOST

#include <boost/stacktrace.hpp>

namespace arf::diagnostics {

// B7: no throw, trap or terminate is raised here; an unresolved frame is written as its
// address by the backend. The text format is not fixed (B8).
std::string stacktrace() {
    return boost::stacktrace::to_string(boost::stacktrace::stacktrace());
}

}// namespace arf::diagnostics

#endif
