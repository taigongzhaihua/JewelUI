#include <catch_amalgamated.hpp>

#include <jewel/core/log.hpp>

#include "support/assert_sink.hpp"

TEST_CASE("Log levels have stable names", "[log]") {
    CHECK(jewel::toString(jewel::LogLevel::Trace) == "trace");
    CHECK(jewel::toString(jewel::LogLevel::Info) == "info");
    CHECK(jewel::toString(jewel::LogLevel::Critical) == "critical");
}

TEST_CASE("The log threshold is configurable", "[log]") {
    const jewel::LogLevel previous = jewel::logLevel();

    jewel::setLogLevel(jewel::LogLevel::Critical);
    CHECK(jewel::logLevel() == jewel::LogLevel::Critical);
    CHECK_NOTHROW(jewel::log(jewel::LogLevel::Trace, "filtered out"));

    jewel::setLogLevel(previous);
    CHECK(jewel::logLevel() == previous);
}

TEST_CASE("JEWEL_ASSERT reports the failing expression", "[log]") {
#if !defined(NDEBUG)
    jewel_test::AssertionRecorder recorder;
    const jewel_test::ScopedAssertionSink sink(recorder);

    JEWEL_ASSERT(1 + 1 == 2);
    CHECK(recorder.count.load() == 0);

    JEWEL_ASSERT(1 + 1 == 3);
    CHECK(recorder.count.load() == 1);
    CHECK(recorder.expression == "1 + 1 == 3");
#else
    SUCCEED("assertions are compiled out of release builds");
#endif
}

TEST_CASE("JEWEL_VERIFY always evaluates its condition", "[log]") {
    int evaluations = 0;
    const auto condition = [&evaluations] {
        ++evaluations;
        return true;
    };

    JEWEL_VERIFY(condition());
    CHECK(evaluations == 1);

    JEWEL_ASSERT(condition());
#if !defined(NDEBUG)
    CHECK(evaluations == 2);
#else
    CHECK(evaluations == 1);
#endif
}
