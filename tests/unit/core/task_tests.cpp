#include <catch_amalgamated.hpp>

#include <jewel/core/async_value.hpp>
#include <jewel/core/scheduler.hpp>
#include <jewel/core/task.hpp>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <stdexcept>
#include <stop_token>
#include <thread>
#include <vector>

namespace {

jewel::Task<int> makeValue(int value) {
    co_return value;
}

jewel::Task<void> makeVoid() {
    co_return;
}

jewel::Task<int> makeFailure() {
    throw std::runtime_error("boom");
    co_return 0;
}

template <class Predicate>
bool waitFor(Predicate predicate, std::chrono::milliseconds timeout = std::chrono::seconds(10)) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!predicate()) {
        if (std::chrono::steady_clock::now() >= deadline) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

} // namespace

TEST_CASE("Tasks start eagerly and expose their result", "[task]") {
    auto task = makeValue(7);

    CHECK(task.done());
    CHECK(task.await_resume() == 7);
}

TEST_CASE("Task exceptions surface at await_resume", "[task]") {
    auto task = makeFailure();

    CHECK(task.done());
    CHECK_THROWS_AS(task.await_resume(), std::runtime_error);
}

TEST_CASE("Nested tasks are awaited", "[task]") {
    int completions = 0;
    auto outer = [&]() -> jewel::Task<int> {
        const int inner = co_await makeValue(20);
        ++completions;
        co_return inner + 1;
    };

    auto task = outer();

    CHECK(task.done());
    CHECK(completions == 1);
    CHECK(task.await_resume() == 21);
}

TEST_CASE("Destroying a task destroys its frame", "[task]") {
    int destructions = 0;

    struct Guard {
        int* counter;
        ~Guard() { ++*counter; }
    };

    auto body = [&]() -> jewel::Task<void> {
        const Guard guard{&destructions};
        co_await std::suspend_always{};
        co_return;
    };

    {
        auto task = body();
        CHECK_FALSE(task.done());
        CHECK(destructions == 0);
    }

    // Releasing a suspended task releases its frame and everything in it.
    CHECK(destructions == 1);
}

TEST_CASE("Scheduler::run completes with the worker result", "[scheduler]") {
    std::atomic<bool> completed{false};
    std::atomic<int> result{0};
    std::atomic<bool> ranOnWorker{false};
    const std::thread::id callerThread = std::this_thread::get_id();

    auto body = [&]() -> jewel::Task<void> {
        result = co_await jewel::Scheduler::instance().run(jewel::Lane::Compute, [&](std::stop_token) {
            ranOnWorker.store(std::this_thread::get_id() != callerThread);
            return 21 * 2;
        });
        completed.store(true, std::memory_order_release);
    };

    auto task = body();
    REQUIRE(waitFor([&] { return completed.load(std::memory_order_acquire); }));

    CHECK(result.load() == 42);
    CHECK(ranOnWorker.load());
}

TEST_CASE("Cancelled scheduler work completes with OperationCancelled", "[scheduler]") {
    std::stop_source source;
    source.request_stop();

    std::atomic<bool> completed{false};
    std::atomic<bool> cancelled{false};
    std::atomic<bool> bodyRan{false};

    auto body = [&]() -> jewel::Task<void> {
        try {
            co_await jewel::Scheduler::instance().run(
                jewel::Lane::IO,
                [&](std::stop_token) { bodyRan.store(true); },
                source.get_token());
        } catch (const jewel::OperationCancelled&) {
            cancelled.store(true);
        }
        completed.store(true, std::memory_order_release);
    };

    auto task = body();
    REQUIRE(waitFor([&] { return completed.load(std::memory_order_acquire); }));

    CHECK(cancelled.load());
    CHECK_FALSE(bodyRan.load());
}

TEST_CASE("Scheduler::post runs fire-and-forget work", "[scheduler]") {
    std::atomic<int> counter{0};

    jewel::Scheduler::instance().post(jewel::Lane::Background,
                                      [&] { counter.fetch_add(1, std::memory_order_relaxed); });

    REQUIRE(waitFor([&] { return counter.load(std::memory_order_relaxed) == 1; }));
    CHECK(counter.load() == 1);
}

TEST_CASE("currentStopToken reports the running job token", "[scheduler]") {
    std::stop_source source;
    std::atomic<bool> ran{false};
    std::atomic<bool> hadToken{false};

    jewel::Scheduler::instance().post(
        jewel::Lane::Compute,
        [&] {
            hadToken.store(jewel::currentStopToken().stop_possible());
            ran.store(true, std::memory_order_release);
        },
        source.get_token());

    REQUIRE(waitFor([&] { return ran.load(std::memory_order_acquire); }));
    CHECK(hadToken.load());
}

TEST_CASE("AsyncValue follows the load lifecycle", "[asyncvalue]") {
    const jewel::AsyncValue<int> value;

    CHECK(value.state() == jewel::AsyncState::Idle);
    CHECK_FALSE(value.value().has_value());

    std::vector<jewel::AsyncState> states;
    auto subscription = value.subscribe([&](const jewel::AsyncValue<int>& current) {
        states.push_back(current.state());
    });

    REQUIRE(states.size() == 1);
    CHECK(states[0] == jewel::AsyncState::Idle);

    value.setLoading();
    value.setValue(42);

    CHECK(value.state() == jewel::AsyncState::Success);
    CHECK(value.value() == 42);
    REQUIRE(states.size() == 3);
    CHECK(states[1] == jewel::AsyncState::Loading);
    CHECK(states[2] == jewel::AsyncState::Success);

    value.setError("boom");

    CHECK(value.state() == jewel::AsyncState::Error);
    CHECK(value.error() == "boom");
    CHECK_FALSE(value.value().has_value());
    REQUIRE(states.size() == 4);
    CHECK(states[3] == jewel::AsyncState::Error);

    value.reset();
    CHECK(value.state() == jewel::AsyncState::Idle);
}

TEST_CASE("AsyncValue subscriptions can be released", "[asyncvalue]") {
    const jewel::AsyncValue<int> value;
    int notifications = 0;

    auto subscription = value.subscribe([&](const jewel::AsyncValue<int>&) { ++notifications; });
    CHECK(notifications == 1);

    value.setValue(1);
    CHECK(notifications == 2);

    subscription.unsubscribe();
    value.setValue(2);
    CHECK(notifications == 2);
}

TEST_CASE("Async values report stable state names", "[asyncvalue]") {
    CHECK(jewel::toString(jewel::AsyncState::Idle) == "Idle");
    CHECK(jewel::toString(jewel::AsyncState::Loading) == "Loading");
    CHECK(jewel::toString(jewel::AsyncState::Success) == "Success");
    CHECK(jewel::toString(jewel::AsyncState::Error) == "Error");
}
