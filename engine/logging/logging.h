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

enum class Topic { Main, Resources, Engine, Game, Network, Detailed };

struct Record {
    spdlog::level::level_enum level;
    Topic topic;
    std::string text;
};

class RecordBuffer {
public:
    const std::vector<Record>& records() const;
    void clear();
    void add(Record record);// called by the test sink

private:
    std::vector<Record> records_;
};

// Connects one test sink to each topic logger; nullptr restores the defaults (ADR-007).
void set_test_sink(RecordBuffer* buffer);

namespace detail {

// Defined in check.cpp; the templates below forward to these.
bool check_failed(bool condition, spdlog::logger& target, std::string_view expression,
                  std::string_view message, std::source_location where);
bool check_failed(bool condition, int fd, std::string_view expression,
                  std::string_view message, std::source_location where);

}// namespace detail

#ifdef ARF_STRIP_MESSAGES

// B10: no message text and no stack trace; the return value is unchanged.
bool check(bool condition, std::string_view, std::string_view);
bool check(spdlog::logger& target, bool condition, std::string_view, std::string_view);
bool check(int fd, bool condition, std::string_view, std::string_view);

#else

// Returns false and logs one error record only when the condition is false (B8).
// The message is formatted only on failure, as required by the module contract.
template <class... Args>
bool check(bool condition, std::string_view expression, std::format_string<Args...> fmt,
           Args&&... args, std::source_location where = std::source_location::current()) {
    if (!condition) {
        return detail::check_failed(false, main(), expression,
                                    std::format(fmt, std::forward<Args>(args)...), where);
    }
    return true;
}

template <class... Args>
bool check(spdlog::logger& target, bool condition, std::string_view expression,
           std::format_string<Args...> fmt, Args&&... args,
           std::source_location where = std::source_location::current()) {
    if (!condition) {
        return detail::check_failed(false, target, expression,
                                    std::format(fmt, std::forward<Args>(args)...), where);
    }
    return true;
}

template <class... Args>
bool check(int fd, bool condition, std::string_view expression,
           std::format_string<Args...> fmt, Args&&... args,
           std::source_location where = std::source_location::current()) {
    if (!condition) {
        return detail::check_failed(false, fd, expression,
                                    std::format(fmt, std::forward<Args>(args)...), where);
    }
    return true;
}

#endif

}// namespace arf::logging

#ifdef ARF_STRIP_MESSAGES
#define ARF_CHECK(cond, ...) ::arf::logging::check(static_cast<bool>(cond), "", "")
#define ARF_CHECK_TO(target, cond, ...) \
    ::arf::logging::check((target), static_cast<bool>(cond), "", "")
#else
#define ARF_CHECK(cond, ...) ::arf::logging::check(static_cast<bool>(cond), #cond, __VA_ARGS__)
#define ARF_CHECK_TO(target, cond, ...) \
    ::arf::logging::check((target), static_cast<bool>(cond), #cond, __VA_ARGS__)
#endif
