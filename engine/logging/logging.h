#pragma once

#include <spdlog/spdlog.h>

#include <string>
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

}// namespace arf::logging
