#pragma once

#include "logging.h"

#include <format>
#include <source_location>
#include <string_view>
#include <utility>

#define ARF_CHECK_ALWAYS 1

namespace arf::logging::detail {

// Defined in check.cpp.
bool check_failed(bool condition,
                  spdlog::logger& target,
                  std::string_view expression,
                  std::string_view message,
                  std::source_location where);
bool check_failed(bool condition,
                  int fd,
                  std::string_view expression,
                  std::string_view message,
                  std::source_location where);

// Returns true when the condition holds. Otherwise formats the message (only on failure, B8)
// and reports it to the target: a logger or a file descriptor.
// Used only through the ARF_CHECK macros, which pass the call-site location.
template <class Target, class... Args>
bool check_impl(Target&& target,
                bool condition,
                std::source_location where,
                std::string_view expression,
                std::format_string<Args...> fmt,
                Args&&... args) {
    if (condition) {
        return true;
    }
    return check_failed(false,
                        std::forward<Target>(target),
                        expression,
                        std::format(fmt, std::forward<Args>(args)...),
                        where);
}

}// namespace arf::logging::detail

// The macros are the public interface. They capture the call-site location.
// A check whose group is 0 yields true and does not evaluate its condition or its target (B20).
#ifdef ARF_STRIP_MESSAGES

// B10: no message text and no stack trace; the return value is unchanged.
#define ARF_CHECK_IN_TO(target, group, cond, ...) \
    (ARF_CHECK_##group ? ::arf::logging::detail::check_impl( \
        (target), static_cast<bool>(cond), std::source_location::current(), "", "") : true)
#define ARF_CHECK_TO(target, cond, ...) \
    (ARF_CHECK_ALWAYS ? ::arf::logging::detail::check_impl( \
        (target), static_cast<bool>(cond), std::source_location::current(), "", "") : true)
#define ARF_CHECK_IN(group, cond, ...) \
    (ARF_CHECK_##group ? ::arf::logging::detail::check_impl( \
        ::arf::logging::main(), static_cast<bool>(cond), \
        std::source_location::current(), "", "") : true)
#define ARF_CHECK(cond, ...) \
    (ARF_CHECK_ALWAYS ? ::arf::logging::detail::check_impl( \
        ::arf::logging::main(), static_cast<bool>(cond), \
        std::source_location::current(), "", "") : true)

#else

#define ARF_CHECK_IN_TO(target, group, cond, ...) \
    (ARF_CHECK_##group ? ::arf::logging::detail::check_impl( \
        (target), static_cast<bool>(cond), std::source_location::current(), #cond, \
        __VA_ARGS__) : true)
#define ARF_CHECK_TO(target, cond, ...) \
    (ARF_CHECK_ALWAYS ? ::arf::logging::detail::check_impl( \
        (target), static_cast<bool>(cond), std::source_location::current(), #cond, \
        __VA_ARGS__) : true)
#define ARF_CHECK_IN(group, cond, ...) \
    (ARF_CHECK_##group ? ::arf::logging::detail::check_impl( \
        ::arf::logging::main(), static_cast<bool>(cond), \
        std::source_location::current(), #cond, __VA_ARGS__) : true)
#define ARF_CHECK(cond, ...) \
    (ARF_CHECK_ALWAYS ? ::arf::logging::detail::check_impl( \
        ::arf::logging::main(), static_cast<bool>(cond), \
        std::source_location::current(), #cond, __VA_ARGS__) : true)

#endif
