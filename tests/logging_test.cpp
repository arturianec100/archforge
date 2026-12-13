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

std::string read_all(int fd) {
    std::array<char, 1024> chunk{};
    std::string text;
    ssize_t n;
    while ((n = ::read(fd, chunk.data(), chunk.size())) > 0) {
        text.append(chunk.data(), static_cast<std::size_t>(n));
    }
    return text;
}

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
#ifndef ARF_STRIP_MESSAGES
    CHECK(record.text.find("check failed: false: value 42") != std::string::npos);
#else
    CHECK(record.text.empty());
#endif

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

TEST_CASE("logging: check to logger object (B8, B21)") {
    initialize_once();
    arf::logging::RecordBuffer buffer;
    TestSinkGuard guard(buffer);

    CHECK(ARF_CHECK_TO(arf::logging::game(), true, "ok {}", 1));
    CHECK(buffer.records().empty());

    CHECK_FALSE(ARF_CHECK_TO(arf::logging::game(), false, "logger {}", 9));
    REQUIRE(buffer.records().size() == 1);
    const auto& record = buffer.records().front();
    CHECK(record.level == spdlog::level::err);
    CHECK(record.topic == arf::logging::Topic::Game);
#ifndef ARF_STRIP_MESSAGES
    CHECK(record.text.find("check failed: false: logger 9") != std::string::npos);
#else
    CHECK(record.text.empty());
#endif
}

// B22 (undeclared group is a compile error) has no runtime test: it is verified by a build
// that uses an undeclared group failing to compile.
TEST_CASE("logging: group check to main (B20)") {
    initialize_once();
    arf::logging::RecordBuffer buffer;
    TestSinkGuard guard(buffer);

    int evaluations = 0;
    auto condition = [&] {
        ++evaluations;
        return false;
    };
    const bool result = ARF_CHECK_IN(MATH_HOT, condition(), "group main {}", 2);
#if ARF_CHECK_MATH_HOT
    CHECK_FALSE(result);
    CHECK(evaluations == 1);
    REQUIRE(buffer.records().size() == 1);
    CHECK(buffer.records().front().topic == arf::logging::Topic::Main);
    CHECK(buffer.records().front().level == spdlog::level::err);
#ifndef ARF_STRIP_MESSAGES
    CHECK(buffer.records().front().text.find("group main 2") != std::string::npos);
#else
    CHECK(buffer.records().front().text.empty());
#endif
#else
    CHECK(result);
    CHECK(evaluations == 0);
    CHECK(buffer.records().empty());
#endif
}

TEST_CASE("logging: group check to logger (B20)") {
    initialize_once();
    arf::logging::RecordBuffer buffer;
    TestSinkGuard guard(buffer);

    int evaluations = 0;
    int target_evaluations = 0;
    auto condition = [&] {
        ++evaluations;
        return false;
    };
    auto target = [&]() -> spdlog::logger& {
        ++target_evaluations;
        return arf::logging::game();
    };
    const bool result = ARF_CHECK_IN_TO(target(), MATH_HOT, condition(), "group logger {}", 3);
#if ARF_CHECK_MATH_HOT
    CHECK_FALSE(result);
    CHECK(evaluations == 1);
    CHECK(target_evaluations == 1);
    REQUIRE(buffer.records().size() == 1);
    CHECK(buffer.records().front().topic == arf::logging::Topic::Game);
    CHECK(buffer.records().front().level == spdlog::level::err);
#ifndef ARF_STRIP_MESSAGES
    CHECK(buffer.records().front().text.find("group logger 3") != std::string::npos);
#else
    CHECK(buffer.records().front().text.empty());
#endif
#else
    CHECK(result);
    CHECK(evaluations == 0);
    CHECK(target_evaluations == 0);
    CHECK(buffer.records().empty());
#endif
}

TEST_CASE("logging: group check to fd (B20, B11)") {
    int fds[2];
    REQUIRE(::pipe(fds) == 0);

    int evaluations = 0;
    int target_evaluations = 0;
    auto condition = [&] {
        ++evaluations;
        return false;
    };
    auto target = [&] {
        ++target_evaluations;
        return fds[1];
    };
    const bool result = ARF_CHECK_IN_TO(target(), MATH_HOT, condition(), "group fd {}", 4);
    ::close(fds[1]);
    const std::string text = read_all(fds[0]);
    ::close(fds[0]);
#if ARF_CHECK_MATH_HOT
    CHECK_FALSE(result);
    CHECK(evaluations == 1);
    CHECK(target_evaluations == 1);
#ifndef ARF_STRIP_MESSAGES
    CHECK(text.find("group fd 4") != std::string::npos);
#else
    CHECK(text.empty());
#endif
#else
    CHECK(result);
    CHECK(evaluations == 0);
    CHECK(target_evaluations == 0);
    CHECK(text.empty());
#endif
}

TEST_CASE("logging: accessors return the same object (B5)") {
    initialize_once();
    CHECK(&arf::logging::main() == &arf::logging::main());
    CHECK(&arf::logging::resources() == &arf::logging::resources());
    CHECK(&arf::logging::engine() == &arf::logging::engine());
    CHECK(&arf::logging::game() == &arf::logging::game());
    CHECK(&arf::logging::network() == &arf::logging::network());
    CHECK(&arf::logging::detailed() == &arf::logging::detailed());
}

TEST_CASE("logging: test sink restores defaults (ADR-007)") {
    initialize_once();
    arf::logging::RecordBuffer buffer;
    {
        TestSinkGuard guard(buffer);
        CHECK_FALSE(ARF_CHECK(false, "before restore {}", 1));
        REQUIRE(buffer.records().size() == 1);
    }
    buffer.clear();
    arf::logging::main().warn("after restore");
    CHECK(buffer.records().empty());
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

TEST_CASE("logging: stripped check to logger keeps the result (B10)") {
    initialize_once();
    arf::logging::RecordBuffer buffer;
    TestSinkGuard guard(buffer);

    CHECK_FALSE(ARF_CHECK_TO(arf::logging::game(), false, "message {}", 1));
    REQUIRE(buffer.records().size() == 1);
    CHECK(buffer.records().front().text.empty());
    CHECK(buffer.records().front().topic == arf::logging::Topic::Game);
}
#endif
