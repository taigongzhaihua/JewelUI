#include <catch_amalgamated.hpp>

#include <jewel/core/binding.hpp>
#include <jewel/core/computed.hpp>
#include <jewel/core/observable_object.hpp>
#include <jewel/core/property.hpp>
#include <jewel/core/ref.hpp>

#include <memory>
#include <string>
#include <vector>

namespace {

class ViewModel : public jewel::ObservableObject {
public:
    jewel::Property<int> count{1};
    jewel::Computed<int> doubled = jewel::computed([this] { return count.get() * 2; });
};

} // namespace

TEST_CASE("bind() observes a property", "[binding]") {
    jewel::Property<int> property{3};
    const auto binding = jewel::bind(property);

    CHECK(binding.isConnected());
    CHECK(binding.mode() == jewel::BindingMode::OneWay);
    CHECK(binding.value() == 3);
    CHECK_FALSE(binding.canWrite());

    std::vector<int> received;
    const auto subscription = binding.subscribe([&](const int& value) { received.push_back(value); });

    property.set(4);
    REQUIRE(received.size() == 1);
    CHECK(received[0] == 4);
    CHECK(binding.value() == 4);
}

TEST_CASE("A binding disconnects when its source dies", "[binding]") {
    auto property = std::make_unique<jewel::Property<int>>(7);
    auto binding = jewel::bind(*property);
    auto subscription = binding.subscribe([](const int&) {});

    CHECK(binding.isConnected());
    CHECK(binding.value() == 7);

    property.reset();

    CHECK_FALSE(binding.isConnected());
    CHECK(binding.value() == 7);
    CHECK_FALSE(subscription.active());
    CHECK(binding.withFallback(42).value() == 42);
}

TEST_CASE("bind() observes a property member of an object", "[binding]") {
    auto model = jewel::Ref<ViewModel>(new ViewModel());
    auto binding = jewel::bind(model, &ViewModel::count);

    CHECK(binding.isConnected());
    CHECK(binding.value() == 1);

    model->count.set(5);
    CHECK(binding.value() == 5);

    model.reset();

    CHECK_FALSE(binding.isConnected());
    CHECK(binding.value() == 5);
}

TEST_CASE("bind() observes a computed member", "[binding]") {
    auto model = jewel::Ref<ViewModel>(new ViewModel());
    auto binding = jewel::bind(model, &ViewModel::doubled);

    CHECK(binding.value() == 2);
    CHECK_FALSE(binding.canWrite());

    model->count.set(4);
    CHECK(binding.value() == 8);
}

TEST_CASE("bindTwoWay writes back to the source", "[binding]") {
    auto model = jewel::Ref<ViewModel>(new ViewModel());
    auto binding = jewel::bindTwoWay(model, &ViewModel::count);

    CHECK(binding.mode() == jewel::BindingMode::TwoWay);
    CHECK(binding.canWrite());

    int observed = 0;
    const auto subscription = model->count.subscribe([&](const int& value) { observed = value; });

    binding.write(9);

    CHECK(model->count.get() == 9);
    CHECK(observed == 9);
    CHECK(binding.value() == 9);
}

TEST_CASE("bindTwoWay works on a plain property", "[binding]") {
    jewel::Property<int> property{0};
    auto binding = jewel::bindTwoWay(property);

    CHECK(binding.canWrite());
    binding.write(5);
    CHECK(property.get() == 5);

    const auto oneWay = jewel::bind(property);
    CHECK_FALSE(oneWay.canWrite());
    oneWay.write(7);
    CHECK(property.get() == 5);
}

TEST_CASE("map() transforms binding values", "[binding]") {
    jewel::Property<int> property{2};
    auto squared = jewel::bind(property).map([](const int& value) { return value * value; });

    CHECK(squared.isConnected());
    CHECK(squared.value() == 4);

    std::vector<int> received;
    const auto subscription = squared.subscribe([&](const int& value) { received.push_back(value); });

    property.set(3);
    REQUIRE(received.size() == 1);
    CHECK(received[0] == 9);
    CHECK(squared.value() == 9);
}

TEST_CASE("constant() exposes a fixed value", "[binding]") {
    const auto binding = jewel::constant<std::string>("hello");

    CHECK(binding.isConnected());
    CHECK(binding.value() == "hello");
    CHECK_FALSE(binding.canWrite());

    const auto subscription = binding.subscribe([](const std::string&) {});
    CHECK_FALSE(subscription.active());
}

TEST_CASE("An empty binding is inert", "[binding]") {
    const jewel::Binding<int> binding;

    CHECK_FALSE(binding.isConnected());
    CHECK_FALSE(binding.canWrite());
    CHECK(binding.value() == 0);

    const auto subscription = binding.subscribe([](const int&) {});
    CHECK_FALSE(subscription.active());

    CHECK_NOTHROW(binding.write(3));
}

TEST_CASE("Binding modes are reported", "[binding]") {
    CHECK(jewel::toString(jewel::BindingMode::OneWay) == "OneWay");
    CHECK(jewel::toString(jewel::BindingMode::TwoWay) == "TwoWay");
    CHECK(jewel::toString(jewel::BindingMode::OneTime) == "OneTime");
    CHECK(jewel::toString(jewel::BindingMode::OneWayToSource) == "OneWayToSource");

    jewel::Property<int> property{0};
    const auto twoWay = jewel::bind(property).withMode(jewel::BindingMode::TwoWay);
    CHECK(twoWay.mode() == jewel::BindingMode::TwoWay);
    CHECK(twoWay.canWrite());
}
