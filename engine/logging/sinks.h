#pragma once

#include "logging.h"

#include <spdlog/details/null_mutex.h>
#include <spdlog/sinks/base_sink.h>

namespace arf::logging {

// Each sink has its own pattern: there is no shared format.
constexpr const char* CONSOLE_PATTERN = "%v";
constexpr const char* FILE_PATTERN = "[%Y-%m-%d %H:%M:%S] [%l] [%n] %v";
constexpr const char* EMSCRIPTEN_PATTERN = "[%l] %v";
constexpr const char* DETAILED_PATTERN = "[%l] [%n] %v";

spdlog::sink_ptr make_stderr_sink();
spdlog::sink_ptr make_console_sink();
spdlog::sink_ptr make_detailed_sink();

// All sinks are single-thread: null_mutex, no ARF_LOG_MT.
class TestSink : public spdlog::sinks::base_sink<spdlog::details::null_mutex> {
public:
    TestSink(RecordBuffer* buffer, Topic topic);

protected:
    void sink_it_(const spdlog::details::log_msg& msg) override;
    void flush_() override;

private:
    RecordBuffer* buffer_;
    Topic topic_;
};

}// namespace arf::logging
