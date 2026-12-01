#include <catch_amalgamated.hpp>

#include <jewel/core/computed.hpp>
#include <jewel/core/observable_collection.hpp>
#include <jewel/core/property.hpp>

#include <optional>
#include <vector>

TEST_CASE("Computed values follow their dependencies", "[computed]") {
    jewel::Property<int> source{2};
    int evaluations = 0;
    auto doubled = jewel::computed([&] {
        ++evaluations;
        return source.get() * 2;
    });

    CHECK(doubled.get() == 4);
    CHECK(evaluations == 1);

    // Cached until a dependency changes.
    CHECK(doubled.get() == 4);
    CHECK(evaluations == 1);

    source.set(5);
    CHECK(doubled.get() == 10);
    CHECK(evaluations == 2);
}

TEST_CASE("Computed values only track the active branch", "[computed]") {
    jewel::Property<bool> useLeft{true};
    jewel::Property<int> left{1};
    jewel::Property<int> right{2};

    int evaluations = 0;
    auto selected = jewel::computed([&] {
        ++evaluations;
        return useLeft.get() ? left.get() : right.get();
    });

    CHECK(selected.get() == 1);
    CHECK(evaluations == 1);

    // The inactive branch is not a dependency.
    right.set(20);
    CHECK(selected.get() == 1);
    CHECK(evaluations == 1);

    // Switching the branch re-tracks dependencies.
    useLeft.set(false);
    CHECK(selected.get() == 20);
    CHECK(evaluations == 2);

    left.set(10);
    CHECK(selected.get() == 20);
    CHECK(evaluations == 2);

    right.set(30);
    CHECK(selected.get() == 30);
    CHECK(evaluations == 3);
}

TEST_CASE("Computed subscribers receive recomputed values", "[computed]") {
    jewel::Property<int> source{1};
    auto doubled = jewel::computed([&] { return source.get() * 2; });

    std::vector<int> received;
    auto subscription = doubled.subscribe([&](const int& value) { received.push_back(value); });

    source.set(5);
    REQUIRE(received.size() == 1);
    CHECK(received[0] == 10);
    CHECK(doubled.get() == 10);

    // Writing the same value does not invalidate the computed.
    source.set(5);
    CHECK(received.size() == 1);
}

TEST_CASE("Computed chains propagate invalidation", "[computed]") {
    jewel::Property<int> source{1};
    auto doubled = jewel::computed([&] { return source.get() * 2; });
    auto plusOne = jewel::computed([&] { return doubled.get() + 1; });

    CHECK(plusOne.get() == 3);

    int notifications = 0;
    auto subscription = plusOne.subscribe([&](const int&) { ++notifications; });

    source.set(4);
    CHECK(plusOne.get() == 9);
    CHECK(notifications == 1);
}

TEST_CASE("Computed values follow collection changes", "[computed]") {
    jewel::ObservableCollection<int> items;
    auto total = jewel::computed([&] {
        int sum = 0;
        for (const int value : items.snapshot()) {
            sum += value;
        }
        return sum;
    });

    CHECK(total.get() == 0);

    items.add(3);
    items.add(4);
    CHECK(total.get() == 7);

    items.removeAt(0);
    CHECK(total.get() == 4);
}

TEST_CASE("Computed cycles are reported", "[computed]") {
    std::optional<jewel::Computed<int>> first;
    std::optional<jewel::Computed<int>> second;

    first.emplace(jewel::computed([&] { return second->get() + 1; }));
    second.emplace(jewel::computed([&] { return first->get() + 1; }));

    CHECK_THROWS_AS(first->get(), jewel::LogicError);
}

TEST_CASE("Computed survives a throwing evaluator", "[computed]") {
    jewel::Property<int> source{0};
    int attempts = 0;
    auto unstable = jewel::computed([&] {
        ++attempts;
        const int value = source.get();
        if (value < 0) {
            throw std::runtime_error("negative");
        }
        return value;
    });

    CHECK(unstable.get() == 0);
    source.set(-1);
    CHECK_THROWS_AS(unstable.get(), std::runtime_error);

    source.set(2);
    CHECK(unstable.get() == 2);
    CHECK(attempts == 3);
}
