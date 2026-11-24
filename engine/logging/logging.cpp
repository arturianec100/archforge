#include "logging.h"

#include "common/numtypes.h"
#include "sinks.h"

#include <spdlog/sinks/basic_file_sink.h>

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace arf::logging {
namespace {

constexpr size_t TOPIC_COUNT = 5;
constexpr std::array<std::string_view, TOPIC_COUNT> TOPIC_NAMES = {
    "main", "resources", "engine", "game", "network"};
constexpr std::array<Topic, TOPIC_COUNT> TOPICS = {
    Topic::Main, Topic::Resources, Topic::Engine, Topic::Game, Topic::Network};
struct State {
    std::array<std::shared_ptr<spdlog::logger>, TOPIC_COUNT> topics;
    std::array<std::vector<spdlog::sink_ptr>, TOPIC_COUNT> default_topic_sinks;
    std::vector<spdlog::sink_ptr> default_detailed_sinks;
    std::shared_ptr<spdlog::logger> detailed;
    bool initialized = false;
};
State make_default_state() {
    State s;
    for (size_t i = 0; i < TOPIC_COUNT; ++i) {
        auto sink = make_stderr_sink();
        s.topics[i] = std::make_shared<spdlog::logger>(std::string(TOPIC_NAMES[i]), sink);
        s.topics[i]->set_level(spdlog::level::err);
        s.topics[i]->flush_on(spdlog::level::err);
        s.default_topic_sinks[i] = {sink};
    }
    s.detailed = std::make_shared<spdlog::logger>("detailed", make_detailed_sink());
    s.detailed->set_level(spdlog::level::err);
    s.detailed->flush_on(spdlog::level::err);
    s.default_detailed_sinks = s.detailed->sinks();
    return s;
}
State& state() {
    static State s = make_default_state();
    return s;
}

}// namespace

bool init(InitSettings settings) {
    State& s = state();
    if (s.initialized) {
        ARF_CHECK(false, "logging::init called twice");
        return false;
    }
    spdlog::sink_ptr error_file;
#ifndef __EMSCRIPTEN__
    if (!settings.error_file_path.empty()) {
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_st>(settings.error_file_path,
                                                                        false);
        sink->set_pattern(FILE_PATTERN);
        sink->set_level(spdlog::level::err);
        error_file = sink;
    }
#else
    (void)settings;
#endif
    const auto level = static_cast<spdlog::level::level_enum>(SPDLOG_ACTIVE_LEVEL);
    for (size_t i = 0; i < TOPIC_COUNT; ++i) {
        std::vector<spdlog::sink_ptr> sinks{make_console_sink()};
        if (error_file) {
            sinks.push_back(error_file);
        }
        s.topics[i]->sinks() = sinks;
        s.topics[i]->set_level(level);
        s.default_topic_sinks[i] = std::move(sinks);
    }
    s.detailed->sinks() = {make_detailed_sink()};
    s.detailed->set_level(level);
    s.default_detailed_sinks = s.detailed->sinks();
    s.initialized = true;
    return true;
}
spdlog::logger& main() {
    return *state().topics[0];
}
spdlog::logger& resources() {
    return *state().topics[1];
}
spdlog::logger& engine() {
    return *state().topics[2];
}
spdlog::logger& game() {
    return *state().topics[3];
}
spdlog::logger& network() {
    return *state().topics[4];
}
spdlog::logger& detailed() {
    return *state().detailed;
}

void set_test_sink(RecordBuffer* buffer) {
    State& s = state();
    if (buffer == nullptr) {
        for (size_t i = 0; i < TOPIC_COUNT; ++i) {
            s.topics[i]->sinks() = s.default_topic_sinks[i];
        }
        s.detailed->sinks() = s.default_detailed_sinks;
        return;
    }
    for (size_t i = 0; i < TOPIC_COUNT; ++i) {
        auto sink = std::make_shared<TestSink>(buffer, TOPICS[i]);
        sink->set_pattern(CONSOLE_PATTERN);
        s.topics[i]->sinks() = {sink};
    }
}

const std::vector<Record>& RecordBuffer::records() const {
    return records_;
}
void RecordBuffer::clear() {
    records_.clear();
}
void RecordBuffer::add(Record record) {
    records_.push_back(std::move(record));
}

}// namespace arf::logging
