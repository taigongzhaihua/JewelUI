#include <catch_amalgamated.hpp>

#include <jewel/core/observable_collection.hpp>

#include <stdexcept>
#include <thread>
#include <vector>

namespace {

class Recorder {
public:
    void record(const jewel::CollectionChange& change) {
        changes.push_back(change);
    }

    std::vector<jewel::CollectionChange> changes;
};

} // namespace

TEST_CASE("Collections report added items", "[collection]") {
    jewel::ObservableCollection<int> items;
    Recorder recorder;
    const auto subscription = items.subscribe([&](const jewel::CollectionChange& change) {
        recorder.record(change);
    });

    items.add(10);
    items.add(20);

    CHECK(items.size() == 2);
    CHECK(items.snapshot() == std::vector<int>{10, 20});
    REQUIRE(recorder.changes.size() == 2);
    CHECK(recorder.changes[0].kind == jewel::CollectionChangeKind::Add);
    CHECK(recorder.changes[0].index == 0);
    CHECK(recorder.changes[0].count == 1);
    CHECK(recorder.changes[1].index == 1);
}

TEST_CASE("Collections report inserts, replacements and removals", "[collection]") {
    jewel::ObservableCollection<int> items;
    Recorder recorder;
    const auto subscription = items.subscribe([&](const jewel::CollectionChange& change) {
        recorder.record(change);
    });

    items.add(1);
    items.insert(1, 3);
    CHECK(items.snapshot() == std::vector<int>{1, 3});

    items.replace(1, 2);
    CHECK(items.snapshot() == std::vector<int>{1, 2});

    items.removeAt(0);
    CHECK(items.snapshot() == std::vector<int>{2});

    REQUIRE(recorder.changes.size() == 4);
    CHECK(recorder.changes[1].kind == jewel::CollectionChangeKind::Add);
    CHECK(recorder.changes[1].index == 1);
    CHECK(recorder.changes[2].kind == jewel::CollectionChangeKind::Replace);
    CHECK(recorder.changes[2].index == 1);
    CHECK(recorder.changes[3].kind == jewel::CollectionChangeKind::Remove);
    CHECK(recorder.changes[3].index == 0);
}

TEST_CASE("Collections report moves and resets", "[collection]") {
    jewel::ObservableCollection<int> items;
    for (int value = 0; value < 3; ++value) {
        items.add(value);
    }

    Recorder recorder;
    const auto subscription = items.subscribe([&](const jewel::CollectionChange& change) {
        recorder.record(change);
    });

    items.move(0, 2);
    CHECK(items.snapshot() == std::vector<int>{1, 2, 0});
    REQUIRE(recorder.changes.size() == 1);
    CHECK(recorder.changes[0].kind == jewel::CollectionChangeKind::Move);
    CHECK(recorder.changes[0].index == 0);
    CHECK(recorder.changes[0].newIndex == 2);

    items.clear();
    CHECK(items.size() == 0);
    REQUIRE(recorder.changes.size() == 2);
    CHECK(recorder.changes[1].kind == jewel::CollectionChangeKind::Reset);
    CHECK(recorder.changes[1].count == 3);
}

TEST_CASE("Collections reject out-of-range access", "[collection]") {
    jewel::ObservableCollection<int> items;
    items.add(1);

    CHECK_THROWS_AS(items.removeAt(1), jewel::LogicError);
    CHECK_THROWS_AS(items.removeAt(0, 2), jewel::LogicError);
    CHECK_THROWS_AS(items.replace(1, 5), jewel::LogicError);
    CHECK_THROWS_AS(items.move(0, 1), jewel::LogicError);
    CHECK_THROWS_AS(items.insert(2, 5), jewel::LogicError);
}

TEST_CASE("Collection subscriptions stop notifying once released", "[collection]") {
    jewel::ObservableCollection<int> items;
    int notifications = 0;
    auto subscription = items.subscribe([&](const jewel::CollectionChange&) { ++notifications; });

    items.add(1);
    CHECK(notifications == 1);

    subscription.unsubscribe();
    items.add(2);
    CHECK(notifications == 1);
}

TEST_CASE("Snapshots stay consistent during concurrent mutations", "[collection]") {
    jewel::ObservableCollection<int> items;
    std::atomic<bool> done{false};

    std::thread writer([&] {
        for (int i = 0; i < 2000; ++i) {
            items.add(i);
        }
        done.store(true, std::memory_order_release);
    });

    std::size_t lastSize = 0;
    bool monotonic = true;
    while (!done.load(std::memory_order_acquire)) {
        const std::vector<int> snapshot = items.snapshot();
        if (snapshot.size() < lastSize) {
            monotonic = false;
        }
        lastSize = snapshot.size();
    }
    writer.join();

    CHECK(monotonic);
    CHECK(items.size() == 2000);
}
