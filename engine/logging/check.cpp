#include "logging.h"

#include "common/numtypes.h"

#if !defined(ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS) && !defined(ARF_STRIP_MESSAGES) &&            \
    !defined(NDEBUG)
#define ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS
#endif

#ifdef ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS
#include "diagnostics/stacktrace.h"
#endif

#include <unistd.h>

#include <string>
#include <string_view>

namespace arf::logging {
namespace {

std::string check_text(std::string_view expression, std::string_view message,
                       std::source_location where) {
#ifdef ARF_STRIP_MESSAGES
    (void)expression;
    (void)message;
    (void)where;
    return {};
#else
    const char* file = where.file_name() != nullptr ? where.file_name() : "";
    std::string text = std::string(file) + ":" + std::to_string(where.line()) + ": check failed";
    if (!expression.empty()) {
        text += ": ";
        text += expression;
    }
    if (!message.empty()) {
        text += ": ";
        text += message;
    }
#if defined(ARF_PRINT_STACKTRACE_IN_FAILED_CHECKS)
    const std::string trace = arf::diagnostics::stacktrace();
    if (!trace.empty()) {
        text += '\n';
        text += trace;
    }
#endif
    return text;
#endif
}

}// namespace

bool detail::check_failed(bool condition, spdlog::logger& target, std::string_view expression,
                          std::string_view message, std::source_location where) {
    if (condition) {
        return true;
    }
    target.error(check_text(expression, message, where));
    return false;
}

bool detail::check_failed(bool condition, int fd, std::string_view expression,
                          std::string_view message, std::source_location where) {
    if (condition) {
        return true;
    }
    const std::string text = check_text(expression, message, where);
    const char* data = text.data();
    size_t left = text.size();
    while (left > 0) {
        const ssize_t written = ::write(fd, data, left);
        if (written <= 0) {
            break;// write errors are ignored (B11)
        }
        data += written;
        left -= static_cast<size_t>(written);
    }
    return false;
}

#ifdef ARF_STRIP_MESSAGES
bool check(bool condition, std::string_view, std::string_view) {
    return detail::check_failed(condition, main(), {}, {}, {});
}

bool check(spdlog::logger& target, bool condition, std::string_view, std::string_view) {
    return detail::check_failed(condition, target, {}, {}, {});
}

bool check(int fd, bool condition, std::string_view, std::string_view) {
    return detail::check_failed(condition, fd, {}, {}, {});
}
#endif

}// namespace arf::logging
