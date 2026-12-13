#pragma once

#include <spdlog/spdlog.h>

#include <format>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace arf::logging {

struct InitSettings {
    std::string error_file_path;
};

// Creates all loggers and sinks. A second call logs a failed check and keeps the first setup (B15).
bool init(InitSettings settings);

// One logger object per topic for the whole process lifetime (B5).
spdlog::logger& main();
spdlog::logger& resources();
spdlog::logger& engine();
spdlog::logger& game();
spdlog::logger& network();
spdlog::logger& detailed();

enum class Topic {
    Main,
    Resources,
    Engine,
    Game,
    Network,
    Detailed
};

struct Record {
    spdlog::level::level_enum level;
    Topic topic;
    std::string text;
};

class RecordBuffer {
public:
    [[nodiscard]] const std::vector<Record>& records() const;
    void clear();
    void add(Record record);// called by the test sink

private:
    std::vector<Record> records_;
};

// Connects one test sink to each topic logger; nullptr restores the defaults (ADR-007).
void set_test_sink(RecordBuffer* buffer);

namespace detail {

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

}// namespace detail

}// namespace arf::logging

// The macros are the public interface. They capture the call-site location.
#ifdef ARF_STRIP_MESSAGES

// B10: no message text and no stack trace; the return value is unchanged.
#define ARF_CHECK(cond, ...)                                                                       \
    ::arf::logging::detail::check_impl(                                                            \
        ::arf::logging::main(), static_cast<bool>(cond), std::source_location::current(), "", "")
#define ARF_CHECK_TO(target, cond, ...)                                                            \
    ::arf::logging::detail::check_impl(                                                            \
        (target), static_cast<bool>(cond), std::source_location::current(), "", "")

#else

#define ARF_CHECK(cond, ...)                                                                       \
    ::arf::logging::detail::check_impl(::arf::logging::main(),                                     \
                                       static_cast<bool>(cond),                                    \
                                       std::source_location::current(),                            \
                                       #cond,                                                      \
                                       __VA_ARGS__)
#define ARF_CHECK_TO(target, cond, ...)                                                            \
    ::arf::logging::detail::check_impl(                                                            \
        (target), static_cast<bool>(cond), std::source_location::current(), #cond, __VA_ARGS__)

#endif
