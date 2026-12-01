#include <catch_amalgamated.hpp>

#include <jewel/core/dispatcher.hpp>
#include <jewel/core/dispatcher_object.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/core/result.hpp>

#include <thread>
#include <utility>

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
