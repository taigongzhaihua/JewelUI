#include <catch_amalgamated.hpp>

#include <jewel/core/dispatcher.hpp>
#include <jewel/core/dispatcher_object.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/core/result.hpp>
#include <jewel/core/task.hpp>

#include <atomic>
#include <chrono>
#include <thread>
#include <utility>
#include <vector>

#include "support/assert_sink.hpp"

namespace {

class Widget : public jewel::DispatcherObject {
public:
    explicit Widget(jewel::Dispatcher& dispatcher) : DispatcherObject(dispatcher) {}
};

} // namespace

TEST_CASE("A dispatcher owns the thread that created it", "[dispatcher]") {
    REQUIRE(jewel::Dispatcher::tryCurrent() == nullptr);
    {
        jewel::Dispatcher dispatcher;

        CHECK(jewel::Dispatcher::tryCurrent() == &dispatcher);
        CHECK(&jewel::Dispatcher::current() == &dispatcher);
        CHECK(dispatcher.checkAccess());
        CHECK(dispatcher.threadId() == std::this_thread::get_id());
        CHECK_NOTHROW(dispatcher.verifyAccess());
    }
    CHECK(jewel::Dispatcher::tryCurrent() == nullptr);
}

TEST_CASE("Dispatcher::current throws without a dispatcher", "[dispatcher]") {
    REQUIRE(jewel::Dispatcher::tryCurrent() == nullptr);
#if !defined(NDEBUG)
    jewel_test::AssertionRecorder recorder;
    const jewel_test::ScopedAssertionSink sink(recorder);
#endif
    CHECK_THROWS_AS(jewel::Dispatcher::current(), jewel::LogicError);
}

TEST_CASE("Foreign threads have no access", "[dispatcher]") {
    jewel::Dispatcher dispatcher;

    bool accessibleFromWorker = true;
    std::thread worker([&dispatcher, &accessibleFromWorker] {
        accessibleFromWorker = dispatcher.checkAccess();
    });
    worker.join();

    CHECK_FALSE(accessibleFromWorker);
    CHECK(dispatcher.checkAccess());
}

TEST_CASE("DispatcherObject follows its dispatcher", "[dispatcher]") {
    jewel::Dispatcher dispatcher;
    auto widget = jewel::Ref<Widget>(new Widget(dispatcher));

    CHECK(widget->checkAccess());
    CHECK(&widget->dispatcher() == &dispatcher);

    bool accessibleFromWorker = true;
    bool workerHasDispatcher = true;
    std::thread worker([&] {
        accessibleFromWorker = widget->checkAccess();
        workerHasDispatcher = jewel::Dispatcher::tryCurrent() != nullptr;
    });
    worker.join();

    CHECK_FALSE(accessibleFromWorker);
    CHECK_FALSE(workerHasDispatcher);
}

TEST_CASE("verifyAccess reports foreign-thread access", "[dispatcher]") {
#if !defined(NDEBUG)
    jewel_test::AssertionRecorder recorder;
    const jewel_test::ScopedAssertionSink sink(recorder);

    jewel::Dispatcher dispatcher;
    auto widget = jewel::Ref<Widget>(new Widget(dispatcher));

    widget->verifyAccess();
    CHECK(recorder.count.load() == 0);

    std::thread worker([&widget] { widget->verifyAccess(); });
    worker.join();
    CHECK(recorder.count.load() == 1);
#else
    SUCCEED("assertions are compiled out of release builds");
#endif
}

TEST_CASE("DispatcherObject reports cross-thread destruction", "[dispatcher]") {
#if !defined(NDEBUG)
    jewel_test::AssertionRecorder recorder;
    const jewel_test::ScopedAssertionSink sink(recorder);

    jewel::Dispatcher dispatcher;
    auto widget = jewel::Ref<Widget>(new Widget(dispatcher));

    std::thread worker([ref = std::move(widget)]() mutable { ref.reset(); });
    worker.join();

    CHECK(recorder.count.load() == 1);
#else
    SUCCEED("assertions are compiled out of release builds");
#endif
}

TEST_CASE("Posted work runs in order on the owning thread", "[dispatcher]") {
    jewel::Dispatcher dispatcher;
    std::vector<int> order;

    dispatcher.post([&] { order.push_back(1); });
    dispatcher.post([&] { order.push_back(2); });
    dispatcher.post([&] { order.push_back(3); });

    CHECK(dispatcher.pendingCount() == 3);
    CHECK(dispatcher.runPending() == 3);
    CHECK(order == std::vector<int>{1, 2, 3});
    CHECK(dispatcher.pendingCount() == 0);
}

TEST_CASE("runPending honours the batch size", "[dispatcher]") {
    jewel::Dispatcher dispatcher;
    int ran = 0;
    for (int i = 0; i < 5; ++i) {
        dispatcher.post([&] { ++ran; });
    }

    CHECK(dispatcher.runPending(2) == 2);
    CHECK(ran == 2);
    CHECK(dispatcher.pendingCount() == 3);

    CHECK(dispatcher.runPending() == 3);
    CHECK(ran == 5);
}

TEST_CASE("Work posted from another thread runs on the owner", "[dispatcher]") {
    jewel::Dispatcher dispatcher;
    std::atomic<bool> posted{false};
    std::thread::id ranOn;

    std::thread worker([&] {
        dispatcher.post([&] { ranOn = std::this_thread::get_id(); });
        posted.store(true, std::memory_order_release);
    });
    worker.join();

    REQUIRE(posted.load());
    CHECK(dispatcher.runPending() == 1);
    CHECK(ranOn == std::this_thread::get_id());
}

TEST_CASE("invoke runs inline on the owning thread", "[dispatcher]") {
    jewel::Dispatcher dispatcher;
    bool ran = false;

    dispatcher.invoke([&] { ran = true; });

    CHECK(ran);
    CHECK(dispatcher.pendingCount() == 0);
}

TEST_CASE("invoke waits for work on the owning thread", "[dispatcher]") {
    jewel::Dispatcher dispatcher;
    std::atomic<bool> returned{false};
    std::thread::id ranOn;

    std::thread worker([&] {
        dispatcher.invoke([&] { ranOn = std::this_thread::get_id(); });
        returned.store(true, std::memory_order_release);
    });

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!returned.load(std::memory_order_acquire) &&
           std::chrono::steady_clock::now() < deadline) {
        dispatcher.runPending();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    worker.join();

    REQUIRE(returned.load());
    CHECK(ranOn == std::this_thread::get_id());
}

TEST_CASE("invoke reports a deadlock instead of blocking forever", "[dispatcher]") {
    jewel_test::AssertionRecorder recorder;
    const jewel_test::ScopedAssertionSink sink(recorder);

    jewel::Dispatcher dispatcher;
    std::atomic<bool> timedOut{false};

    std::thread worker([&] {
        try {
            dispatcher.invoke([] {}, std::chrono::milliseconds(20));
        } catch (const jewel::LogicError&) {
            timedOut.store(true);
        }
    });
    worker.join();

    CHECK(timedOut.load());
    CHECK(recorder.count.load() == 1);
}

TEST_CASE("invokeAsync resumes on the owning thread", "[dispatcher]") {
    jewel::Dispatcher dispatcher;
    const std::thread::id ownerThread = std::this_thread::get_id();
    std::atomic<bool> completed{false};
    std::atomic<bool> safeToDestroy{false};
    std::atomic<bool> resumedOnOwner{false};
    std::atomic<int> computed{0};

    std::atomic<bool> wasPending{false};

    std::thread worker([&] {
        auto body = [&]() -> jewel::Task<void> {
            const int value = co_await dispatcher.invokeAsync([] { return 21; });
            computed.store(value);
            resumedOnOwner.store(std::this_thread::get_id() == ownerThread);
            completed.store(true, std::memory_order_release);
        };

        auto task = body();
        wasPending.store(!task.done(), std::memory_order_release);

        // 拥有者线程在协程到达最后一次挂起之后才发出信号，
        // 因此另一个线程恢复协程时句柄不会被释放。
        while (!safeToDestroy.load(std::memory_order_acquire)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!safeToDestroy.load(std::memory_order_acquire) &&
           std::chrono::steady_clock::now() < deadline) {
        dispatcher.runPending();
        if (completed.load(std::memory_order_acquire)) {
            safeToDestroy.store(true, std::memory_order_release);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    worker.join();

    REQUIRE(completed.load());
    CHECK(wasPending.load());
    CHECK(computed.load() == 21);
    CHECK(resumedOnOwner.load());
}

TEST_CASE("wake handler runs once per posted batch", "[dispatcher]") {
    jewel::Dispatcher dispatcher;
    int wakes = 0;
    dispatcher.setWakeHandler([&] { ++wakes; });
    CHECK(wakes == 0);

    std::thread worker([&dispatcher] {
        dispatcher.post([] {});
        dispatcher.post([] {});
    });
    worker.join();

    CHECK(wakes == 1);
    CHECK(dispatcher.runPending() == 2);
    CHECK(wakes == 1);
}

TEST_CASE("runPending re-arms the wake handler when work remains", "[dispatcher]") {
    jewel::Dispatcher dispatcher;
    int wakes = 0;
    dispatcher.setWakeHandler([&] { ++wakes; });

    dispatcher.post([] {});
    dispatcher.post([] {});
    REQUIRE(wakes == 1);

    CHECK(dispatcher.runPending(1) == 1);
    CHECK(dispatcher.pendingCount() == 1);
    CHECK(wakes == 2);

    CHECK(dispatcher.runPending(1) == 1);
    CHECK(dispatcher.pendingCount() == 0);
    CHECK(wakes == 2);
}

TEST_CASE("work posted during a drain re-arms the wake handler", "[dispatcher]") {
    jewel::Dispatcher dispatcher;
    int wakes = 0;
    dispatcher.setWakeHandler([&] { ++wakes; });
    bool nestedRan = false;

    dispatcher.post([&] { dispatcher.post([&] { nestedRan = true; }); });
    REQUIRE(wakes == 1);

    CHECK(dispatcher.runPending() == 1);
    CHECK_FALSE(nestedRan);
    CHECK(wakes == 2);

    CHECK(dispatcher.runPending() == 1);
    CHECK(nestedRan);
    CHECK(wakes == 2);
}

TEST_CASE("clearing the wake handler stops wake notifications", "[dispatcher]") {
    jewel::Dispatcher dispatcher;
    int wakes = 0;
    dispatcher.setWakeHandler([&] { ++wakes; });
    dispatcher.setWakeHandler({});

    dispatcher.post([] {});
    CHECK(wakes == 0);
    CHECK(dispatcher.runPending() == 1);
}
