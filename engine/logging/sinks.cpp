#include "sinks.h"

#include <spdlog/sinks/stdout_sinks.h>

#include <memory>
#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace arf::logging {

#ifdef __EMSCRIPTEN__
class EmscriptenSink : public spdlog::sinks::base_sink<spdlog::details::null_mutex> {
protected:
    void sink_it_(const spdlog::details::log_msg& msg) override {
        const int flags = EM_LOG_CONSOLE | (msg.level >= spdlog::level::err    ? EM_LOG_ERROR
                                            : msg.level == spdlog::level::warn ? EM_LOG_WARN
                                                                               : EM_LOG_INFO);
        const std::string text(msg.payload.data(), msg.payload.size());
        emscripten_log(flags, "%s", text.c_str());
    }

    void flush_() override {
    }
};
#endif

spdlog::sink_ptr make_stderr_sink() {
    auto sink = std::make_shared<spdlog::sinks::stderr_sink_st>();
    sink->set_pattern(CONSOLE_PATTERN);
    sink->set_level(spdlog::level::err);
    return sink;
}

spdlog::sink_ptr make_console_sink() {
#ifdef __EMSCRIPTEN__
    auto sink = std::make_shared<EmscriptenSink>();
    sink->set_pattern(EMSCRIPTEN_PATTERN);
    return sink;
#else
    return make_stderr_sink();
#endif
}

spdlog::sink_ptr make_detailed_sink() {
#ifdef __EMSCRIPTEN__
    auto sink = std::make_shared<EmscriptenSink>();
#else
    auto sink = std::make_shared<spdlog::sinks::stdout_sink_st>();
#endif
    sink->set_pattern(DETAILED_PATTERN);
    return sink;
}

TestSink::TestSink(RecordBuffer* buffer, Topic topic) : buffer_(buffer), topic_(topic) {
}

void TestSink::sink_it_(const spdlog::details::log_msg& msg) {
    buffer_->add(Record{msg.level, topic_, std::string(msg.payload.data(), msg.payload.size())});
}

void TestSink::flush_() {
}

}// namespace arf::logging
