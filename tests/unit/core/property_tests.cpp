#include <catch_amalgamated.hpp>

#include <jewel/core/detail/property_core.hpp>
#include <jewel/core/property.hpp>

#include <atomic>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>

#include "support/exception_sink.hpp"

namespace {

struct Pair {
    int first = 0;
    int second = 0;

    friend bool operator==(const Pair&, const Pair&) = default;
};

} // namespace

TEST_CASE("Properties hold a value", "[property]") {
    jewel::Property<int> defaulted;
    CHECK(defaulted.get() == 0);

    jewel::Property<int> initialized{7};
    CHECK(initialized.get() == 7);
    CHECK(initialized.equals(7));
    CHECK_FALSE(initialized.equals(8));
}

TEST_CASE("Writes notify only on change unless forced", "[property]") {
    jewel::Property<int> property{1};
    int notifications = 0;
    const auto subscription = property.subscribe([&](const int&) { ++notifications; });

    property.set(1);
    CHECK(notifications == 0);

    property.set(2);
    CHECK(notifications == 1);

    property.setAlways(2);
    CHECK(notifications == 2);

    property = 3;
    CHECK(notifications == 3);
    CHECK(property.get() == 3);
}

TEST_CASE("Changed subscriptions receive both values", "[property]") {
    jewel::Property<int> property{1};
    int previous = 0;
    int current = 0;
    const auto subscription = property.subscribeChanged([&](const int& old, const int& now) {
        previous = old;
        current = now;
    });

    property.set(5);
    CHECK(previous == 1);
    CHECK(current == 5);
}

TEST_CASE("Subscriptions stop notifying once released", "[property]") {
    jewel::Property<int> property{0};
    int notifications = 0;

    auto subscription = property.subscribe([&](const int&) { ++notifications; });
    CHECK(subscription.active());

    property.set(1);
    CHECK(notifications == 1);

    subscription.unsubscribe();
    CHECK_FALSE(subscription.active());

    property.set(2);
    CHECK(notifications == 1);
}

TEST_CASE("Subscriptions outlive the property safely", "[property]") {
    jewel::Subscription subscription;
    {
        jewel::Property<int> property{0};
        subscription = property.subscribe([](const int&) {});
        CHECK(subscription.active());
    }

    CHECK_FALSE(subscription.active());
    subscription.unsubscribe();
}

TEST_CASE("Callback exceptions are reported, not propagated", "[property]") {
    jewel_test::ExceptionRecorder recorder;
    const jewel_test::ScopedExceptionHandler handler(recorder);

    jewel::Property<int> property{0};
    const auto failing = property.subscribe([](const int&) { throw std::runtime_error("boom"); });

    CHECK_NOTHROW(property.set(1));
    CHECK(recorder.count.load() == 1);
    CHECK(property.get() == 1);
}

TEST_CASE("Runaway update chains are cut off", "[property]") {
    jewel::Property<int> property{0};
    int notifications = 0;
    const auto subscription = property.subscribe([&](const int& value) {
        ++notifications;
        property.set(value + 1);
    });

    property.set(1);

    CHECK(notifications == jewel::detail::kMaxPropertyReentrancy);
}

TEST_CASE("Ten thousand updates from another thread are observed consistently", "[property]") {
    jewel::Property<int> property{0};
    std::atomic<bool> done{false};
    std::atomic<bool> monotonic{true};
    std::atomic<int> lastSeen{0};

    std::thread reader([&] {
        while (!done.load(std::memory_order_acquire)) {
            const int value = property.get();
            if (value < lastSeen.load(std::memory_order_relaxed)) {
                monotonic.store(false, std::memory_order_relaxed);
            }
            lastSeen.store(value, std::memory_order_relaxed);
        }
    });

    for (int i = 1; i <= 10000; ++i) {
        property.set(i);
    }
    done.store(true, std::memory_order_release);
    reader.join();

    CHECK(property.get() == 10000);
    CHECK(monotonic.load());
}

TEST_CASE("Concurrent writers keep the value consistent", "[property]") {
    jewel::Property<Pair> property{Pair{0, 0}};
    std::atomic<bool> consistent{true};
    std::atomic<int> notifications{0};

    const auto subscription = property.subscribe([&](const Pair& value) {
        if (value.first != value.second) {
            consistent.store(false, std::memory_order_relaxed);
        }
        notifications.fetch_add(1, std::memory_order_relaxed);
    });

    constexpr int writerCount = 4;
    constexpr int writesPerThread = 2500;

    std::vector<std::thread> writers;
    writers.reserve(writerCount);
    for (int writer = 0; writer < writerCount; ++writer) {
        writers.emplace_back([&property, writer] {
            for (int i = 0; i < writesPerThread; ++i) {
                const int value = writer * writesPerThread + i + 1;
                property.set(Pair{value, value});
            }
        });
    }
    for (std::thread& writer : writers) {
        writer.join();
    }

    const Pair finalValue = property.get();
    CHECK(finalValue.first == finalValue.second);
    CHECK(finalValue.first >= 1);
    CHECK(finalValue.first <= writerCount * writesPerThread);
    CHECK(consistent.load());
    CHECK(notifications.load() <= writerCount * writesPerThread);
}
