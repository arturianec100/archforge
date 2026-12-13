#include "logging/check.h"
#include "logging/logging.h"

#include <doctest/doctest.h>
#include <unistd.h>

#include <array>
#include <cstddef>
#include <string>

namespace {

bool initialize_once() {
    static const bool initialized = arf::logging::init({});
    return initialized;
}

class TestSinkGuard {
public:
    explicit TestSinkGuard(arf::logging::RecordBuffer& buffer) {
        arf::logging::set_test_sink(&buffer);
    }
    ~TestSinkGuard() {
        arf::logging::set_test_sink(nullptr);
    }

    TestSinkGuard(const TestSinkGuard&) = delete;
    TestSinkGuard& operator=(const TestSinkGuard&) = delete;
};

}// namespace

TEST_CASE("logging: check records failures only (B8, B2)") {
    initialize_once();
    arf::logging::RecordBuffer buffer;
    TestSinkGuard guard(buffer);

    CHECK(ARF_CHECK(true, "ok", "value {}", 1));
    CHECK(buffer.records().empty());

    CHECK_FALSE(ARF_CHECK(false, "value {}", 42));
    REQUIRE(buffer.records().size() == 1);
    const auto& record = buffer.records().front();
    CHECK(record.level == spdlog::level::err);
    CHECK(record.topic == arf::logging::Topic::Main);
    CHECK(record.text.find("check failed: false: value 42") != std::string::npos);

    buffer.clear();
    auto& game = arf::logging::game();
    const auto level = game.level();
    game.set_level(spdlog::level::warn);
    game.warn("w");
    game.set_level(level);
    REQUIRE(buffer.records().size() == 1);
    CHECK(buffer.records().front().level == spdlog::level::warn);
    CHECK(buffer.records().front().topic == arf::logging::Topic::Game);
}

TEST_CASE("logging: trace calls disappear above trace (B1)") {
    initialize_once();
    arf::logging::RecordBuffer buffer;
    TestSinkGuard guard(buffer);

    bool evaluated = false;
    SPDLOG_LOGGER_TRACE(&arf::logging::main(), "{}", [&] {
        evaluated = true;
        return 1;
    }());
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    CHECK(evaluated);
    REQUIRE(buffer.records().size() == 1);
    CHECK(buffer.records().front().level == spdlog::level::trace);
#else
    CHECK_FALSE(evaluated);
    CHECK(buffer.records().empty());
#endif
}

TEST_CASE("logging: init sets levels and the detailed logger (B3, B7)") {
    CHECK(initialize_once());
    const auto expected = static_cast<spdlog::level::level_enum>(SPDLOG_ACTIVE_LEVEL);
    CHECK(arf::logging::main().level() == expected);
    CHECK(arf::logging::resources().level() == expected);
    CHECK(arf::logging::engine().level() == expected);
    CHECK(arf::logging::game().level() == expected);
    CHECK(arf::logging::network().level() == expected);

    auto& detailed = arf::logging::detailed();
    CHECK(detailed.level() == expected);
    REQUIRE(detailed.sinks().size() == 1);
    CHECK(detailed.sinks().front()->level() == spdlog::level::trace);
}

TEST_CASE("logging: a second init is rejected (B15)") {
    initialize_once();
    arf::logging::RecordBuffer buffer;
    TestSinkGuard guard(buffer);
    auto* main_before = &arf::logging::main();
    const auto level_before = arf::logging::main().level();

    CHECK_FALSE(arf::logging::init({}));
    REQUIRE(buffer.records().size() == 1);
    CHECK(buffer.records().front().level == spdlog::level::err);
    CHECK(&arf::logging::main() == main_before);
    CHECK(arf::logging::main().level() == level_before);
}

TEST_CASE("logging: fd overload writes the text (B11)") {
    int fds[2];
    REQUIRE(::pipe(fds) == 0);
    CHECK_FALSE(ARF_CHECK_TO(fds[1], false, "fd {}", 7));
    ::close(fds[1]);
    std::array<char, 1024> chunk{};
    std::string text;
    ssize_t n;
    while ((n = ::read(fds[0], chunk.data(), chunk.size())) > 0) {
        text.append(chunk.data(), static_cast<std::size_t>(n));
    }
    ::close(fds[0]);
#ifndef ARF_STRIP_MESSAGES
    CHECK(text.find("fd 7") != std::string::npos);
#endif
}

#ifdef ARF_STRIP_MESSAGES
TEST_CASE("logging: stripped check keeps the result (B10)") {
    initialize_once();
    arf::logging::RecordBuffer buffer;
    TestSinkGuard guard(buffer);

    CHECK_FALSE(ARF_CHECK(false, "message {}", 1));
    REQUIRE(buffer.records().size() == 1);
    CHECK(buffer.records().front().text.empty());
}
#endif
