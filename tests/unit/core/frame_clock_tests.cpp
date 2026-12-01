#include <catch_amalgamated.hpp>

#include <jewel/core/frame_clock.hpp>

#include <chrono>

TEST_CASE("FrameClock starts empty", "[frameclock]") {
    const jewel::FrameClock clock;

    CHECK(clock.frameIndex() == 0);
    CHECK(clock.current().frameIndex == 0);
    CHECK(clock.instantaneousFrameRate() == 0.0);
}

TEST_CASE("FrameClock advances monotonically", "[frameclock]") {
    jewel::FrameClock clock;
    const jewel::FrameTimePoint start = jewel::FrameClock::now();

    const jewel::FrameTime first = clock.tick(start);
    CHECK(first.frameIndex == 1);
    CHECK(first.presentationTime == start);
    CHECK(first.delta == jewel::FrameDuration::zero());

    const jewel::FrameTime second = clock.tick(start + std::chrono::milliseconds(16));
    CHECK(second.frameIndex == 2);
    CHECK(second.delta == std::chrono::milliseconds(16));

    const jewel::FrameTime third = clock.tick(start + std::chrono::milliseconds(24));
    CHECK(third.frameIndex == 3);
    CHECK(third.delta == std::chrono::milliseconds(8));

    CHECK(clock.current().frameIndex == 3);
    CHECK(clock.instantaneousFrameRate() > 120.0);
}

TEST_CASE("FrameClock ignores out-of-order timestamps", "[frameclock]") {
    jewel::FrameClock clock;
    const jewel::FrameTimePoint start = jewel::FrameClock::now();

    clock.tick(start);
    const jewel::FrameTime rewound = clock.tick(start - std::chrono::milliseconds(5));

    CHECK(rewound.delta == jewel::FrameDuration::zero());
    CHECK(clock.frameIndex() == 2);
}

TEST_CASE("FrameClock resets to the initial state", "[frameclock]") {
    jewel::FrameClock clock;
    clock.tick();
    clock.tick();

    clock.reset();

    CHECK(clock.frameIndex() == 0);
    CHECK(clock.current().presentationTime == jewel::FrameTimePoint{});
}
