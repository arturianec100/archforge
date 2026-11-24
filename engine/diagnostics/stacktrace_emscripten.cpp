#include "diagnostics/stacktrace.h"

#ifdef ARF_STACKTRACE_BACKEND_EMSCRIPTEN

#include <emscripten.h>

#include <cstddef>
#include <string>

namespace arf::diagnostics {

// ADR-011: text only, names come from source maps. B7: no throw, trap or terminate here.
std::string stacktrace() {
    constexpr int FLAGS = EM_LOG_C_STACK;
    constexpr int SLACK_BYTES = 16;// the two calls can differ in line numbers

    const int needed = emscripten_get_callstack(FLAGS, nullptr, 0);
    if (needed <= 0) {
        return {};
    }
    std::string text(static_cast<std::size_t>(needed) + SLACK_BYTES, '\0');
    const int written = emscripten_get_callstack(FLAGS, text.data(),
                                                 static_cast<int>(text.size()));
    if (written <= 0) {
        return {};
    }
    // The count includes the terminating zero, which is not part of the string.
    text.resize(static_cast<std::size_t>(written) - 1);
    return text;
}

}// namespace arf::diagnostics

#endif
