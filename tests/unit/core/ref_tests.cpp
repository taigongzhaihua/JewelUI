#include <catch_amalgamated.hpp>

#include <jewel/core/object.hpp>
#include <jewel/core/ref.hpp>

#include <atomic>
#include <thread>
#include <vector>

#include "support/assert_sink.hpp"

namespace {

class Payload : public jewel::Object {
public:
    explicit Payload(int value = 0) : value(value) {}

    int value;
};

class Derived : public Payload {
public:
    Derived() : Payload(42) {}
};

} // namespace

TEST_CASE("Default constructed Ref is empty", "[ref]") {
    jewel::Ref<Payload> ref;

    CHECK(ref.get() == nullptr);
    CHECK_FALSE(static_cast<bool>(ref));
    CHECK((ref == jewel::Ref<Payload>{}));
}

TEST_CASE("Ref copies share ownership", "[ref]") {
    auto ref = jewel::Ref<Payload>(new Payload(7));
    CHECK(ref->refCount() == 1);

    {
        jewel::Ref<Payload> copy = ref;
        CHECK(ref->refCount() == 2);
        CHECK(copy->value == 7);
    }
    CHECK(ref->refCount() == 1);
}

TEST_CASE("Ref moves transfer ownership without touching the count", "[ref]") {
    auto ref = jewel::Ref<Payload>(new Payload(3));

    jewel::Ref<Payload> moved = std::move(ref);

    CHECK_FALSE(static_cast<bool>(ref));
    CHECK(moved->refCount() == 1);
    CHECK(moved->value == 3);
}

TEST_CASE("Ref converts across the Object hierarchy", "[ref]") {
    jewel::Ref<Derived> derived(new Derived());
    jewel::Ref<Payload> base = derived;

    CHECK(derived->refCount() == 2);
    CHECK(base->value == 42);

    jewel::WeakRef<Payload> weak = base;
    CHECK_FALSE(weak.expired());
}

TEST_CASE("An empty WeakRef never locks", "[ref]") {
    jewel::WeakRef<Payload> weak;

    CHECK(weak.expired());
    CHECK_FALSE(static_cast<bool>(weak.lock()));
}

TEST_CASE("WeakRef locks while the object is alive", "[ref]") {
    auto ref = jewel::Ref<Payload>(new Payload(11));
    jewel::WeakRef<Payload> weak = ref;

    CHECK_FALSE(weak.expired());

    jewel::Ref<Payload> locked = weak.lock();
    REQUIRE(static_cast<bool>(locked));
    CHECK(locked.get() == ref.get());
    CHECK(ref->refCount() == 2);

    locked.reset();
    CHECK(ref->refCount() == 1);
}

TEST_CASE("WeakRef expires with the object", "[ref]") {
    jewel::WeakRef<Payload> weak;
    {
        auto ref = jewel::Ref<Payload>(new Payload(5));
        weak = jewel::WeakRef<Payload>(ref);
        CHECK_FALSE(weak.expired());
    }

    CHECK(weak.expired());
    CHECK_FALSE(static_cast<bool>(weak.lock()));
}

TEST_CASE("WeakRef::lock is safe against a concurrent release", "[ref]") {
    std::atomic<bool> start{false};
    std::atomic<int> locks{0};
    std::atomic<int> misses{0};

    jewel::WeakRef<Payload> weak;
    {
        auto ref = jewel::Ref<Payload>(new Payload(1));
        weak = jewel::WeakRef<Payload>(ref);

        std::vector<std::thread> workers;
        workers.reserve(4);
        for (int worker = 0; worker < 4; ++worker) {
            workers.emplace_back([&] {
                while (!start.load(std::memory_order_acquire)) {
                    std::this_thread::yield();
                }
                for (int iteration = 0; iteration < 2000; ++iteration) {
                    if (jewel::Ref<Payload> locked = weak.lock()) {
                        locks.fetch_add(1, std::memory_order_relaxed);
                    } else {
                        misses.fetch_add(1, std::memory_order_relaxed);
                    }
                }
            });
        }

        start.store(true, std::memory_order_release);
        ref.reset();
        for (std::thread& worker : workers) {
            worker.join();
        }
    }

    CHECK(weak.expired());
    CHECK(locks.load() + misses.load() == 8000);
    CHECK_FALSE(static_cast<bool>(weak.lock()));
}

TEST_CASE("Dereferencing an empty Ref trips an assertion", "[ref]") {
#if !defined(NDEBUG)
    jewel_test::AssertionRecorder recorder;
    const jewel_test::ScopedAssertionSink sink(recorder);

    const jewel::Ref<Payload> empty;
    (void)empty.operator->();

    CHECK(recorder.count.load() == 1);
    CHECK(recorder.expression == "ptr_ != nullptr");
#else
    SUCCEED("assertions are compiled out of release builds");
#endif
}
