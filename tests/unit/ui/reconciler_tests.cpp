#include <jewel/ui/component.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "ui/element_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/widget_factory.hpp"
#include "ui/widget_internal.hpp"

using jewel::Component;
using jewel::Dispatcher;
using jewel::Element;
using jewel::Ref;
using jewel::TypeId;
using jewel::Widget;
using jewel::detail::ElementAccess;
using jewel::detail::Reconciler;
using jewel::detail::ReconcileStats;
using jewel::detail::WidgetFactoryRegistry;

namespace {

/// Property snapshot of a label; the reconciler hands it back to `applyElement`.
struct LabelPayload : jewel::detail::ElementPayload {
    std::string text;
    int value = 0;
};

class Label : public Widget {
public:
    explicit Label(Dispatcher& dispatcher) : Widget(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<Label>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    Label& text(std::string newText) {
        if (text_ == newText) {
            return *this;
        }
        text_ = std::move(newText);
        invalidatePaint();
        return *this;
    }

    const std::string& text() const noexcept { return text_; }

    int value = 0;
    int applyCount = 0;

protected:
    std::shared_ptr<const jewel::detail::ElementPayload> snapshotPayload() const override {
        auto payload = std::make_shared<LabelPayload>();
        payload->text = text_;
        payload->value = value;
        return payload;
    }

    void applyElement(const jewel::detail::ElementPayload& payload) override {
        ++applyCount;
        if (const auto* label = dynamic_cast<const LabelPayload*>(&payload)) {
            text_ = label->text;
            value = label->value;
        }
    }

private:
    std::string text_;
};

class Panel : public Widget {
public:
    explicit Panel(Dispatcher& dispatcher) : Widget(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<Panel>(); }

    TypeId typeId() const noexcept override { return typeTag(); }
};

class Badge : public Widget {
public:
    explicit Badge(Dispatcher& dispatcher) : Widget(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<Badge>(); }

    TypeId typeId() const noexcept override { return typeTag(); }
};

/// Component used to check rebuild, mount and unmount notifications.
class Ticker : public Component {
public:
    explicit Ticker(Dispatcher& dispatcher) : Component(dispatcher) {}

    static TypeId typeTag() noexcept { return typeIdOf<Ticker>(); }

    TypeId typeId() const noexcept override { return typeTag(); }

    int counter = 0;
    int mountCount = 0;
    int unmountCount = 0;

protected:
    Element build() override {
        auto payload = std::make_shared<LabelPayload>();
        payload->text = std::to_string(counter);
        return ElementAccess::make(Label::typeTag(), "tick", 0, {}, std::move(payload));
    }

    void onMounted() override { ++mountCount; }

    void onUnmounted() override { ++unmountCount; }
};

WidgetFactoryRegistry makeRegistry() {
    WidgetFactoryRegistry registry;
    registry.add<Label>(Label::typeTag(), "Label");
    registry.add<Panel>(Panel::typeTag(), "Panel");
    registry.add<Badge>(Badge::typeTag(), "Badge");
    registry.add<Ticker>(Ticker::typeTag(), "Ticker");
    return registry;
}

/// Element with children, no property payload.
Element group(Element child) {
    std::vector<Element> children;
    children.push_back(std::move(child));
    return ElementAccess::make(Panel::typeTag(), {}, 0, std::move(children), nullptr);
}

Element labelElement(std::string text, std::string key, std::uint64_t version) {
    auto payload = std::make_shared<LabelPayload>();
    payload->text = std::move(text);
    return ElementAccess::make(Label::typeTag(), std::move(key), version, {}, std::move(payload));
}

Label* asLabel(const Ref<Widget>& widget) {
    return dynamic_cast<Label*>(widget.get());
}

} // namespace

TEST_CASE("Mounting builds the registered widget types", "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);

    const Element tree =
        ElementAccess::make(Panel::typeTag(),
                            "root",
                            0,
                            {group(labelElement("first", "a", 3)), labelElement("second", "b", 4)},
                            nullptr);
    const Ref<Widget> root = reconciler.mount(tree, dispatcher);
    REQUIRE(root != nullptr);
    CHECK(root->typeId() == Panel::typeTag());
    CHECK(root->key() == "root");
    REQUIRE(root->children().size() == 2);

    const Label* first = asLabel(root->children()[0]->children()[0]);
    REQUIRE(first != nullptr);
    CHECK(first->text() == "first");
    CHECK(first->key() == "a");
    CHECK(first->parent() == root->children()[0].get());
    // Mounting applies the payload once.
    CHECK(first->applyCount == 1);

    const Label* second = asLabel(root->children()[1]);
    REQUIRE(second != nullptr);
    CHECK(second->text() == "second");

    // The mounted tree is not loaded yet: nothing is attached to a window.
    CHECK_FALSE(root->isLoaded());
    CHECK(reconciler.stats().mounted == 4);
    CHECK(reconciler.stats().updated == 0);
}

TEST_CASE("An unchanged tree reuses every widget", "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);

    const Element tree = ElementAccess::make(Panel::typeTag(),
                                             "root",
                                             0,
                                             {labelElement("one", "a", 5),
                                              labelElement("two", "b", 6),
                                              group(labelElement("three", {}, 7))},
                                             nullptr);
    const Ref<Widget> root = reconciler.mount(tree, dispatcher);
    REQUIRE(root->children().size() == 3);

    std::vector<Widget*> before;
    for (const Ref<Widget>& child : root->children()) {
        before.push_back(child.get());
    }
    const int applies = asLabel(root->children()[0])->applyCount;

    const ReconcileStats stats = reconciler.reconcile(tree, *root);
    CHECK(stats.mounted == 0);
    CHECK(stats.unmounted == 0);
    CHECK(stats.updated == 0);
    CHECK(stats.moved == 0);
    // Three children plus the label nested in the group.
    CHECK(stats.reused == 4);
    CHECK_FALSE(stats.changed());

    REQUIRE(root->children().size() == 3);
    for (std::size_t index = 0; index < before.size(); ++index) {
        CHECK(root->children()[index].get() == before[index]);
    }
    // The version did not change, so the payload was not applied again.
    CHECK(asLabel(root->children()[0])->applyCount == applies);
}

TEST_CASE("Property changes update in place without touching the structure", "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);

    const Element first =
        ElementAccess::make(Panel::typeTag(), {}, 0, {labelElement("before", "a", 10)}, nullptr);
    const Ref<Widget> root = reconciler.mount(first, dispatcher);
    REQUIRE(root->children().size() == 1);
    const Label* label = asLabel(root->children()[0]);
    REQUIRE(label != nullptr);
    Widget* const labelWidget = root->children()[0].get();
    CHECK(label->text() == "before");

    // Same type, same key, new version and payload.
    const Element second =
        ElementAccess::make(Panel::typeTag(), {}, 0, {labelElement("after", "a", 11)}, nullptr);
    const ReconcileStats stats = reconciler.reconcile(second, *root);
    CHECK(stats.mounted == 0);
    CHECK(stats.unmounted == 0);
    CHECK(stats.updated == 1);
    CHECK(stats.reused == 1);
    CHECK(root->children()[0].get() == labelWidget);
    CHECK(asLabel(root->children()[0])->text() == "after");
    CHECK(asLabel(root->children()[0])->applyCount == 2);
}

TEST_CASE("Keyed reordering keeps the widget state", "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);

    const Element initial = ElementAccess::make(
        Panel::typeTag(),
        "root",
        0,
        {labelElement("a", "a", 20), labelElement("b", "b", 20), labelElement("c", "c", 20)},
        nullptr);
    const Ref<Widget> root = reconciler.mount(initial, dispatcher);
    REQUIRE(root->children().size() == 3);

    Widget* widgetA = root->children()[0].get();
    Widget* widgetB = root->children()[1].get();
    Widget* widgetC = root->children()[2].get();
    // Local state that must survive the reorder.
    asLabel(root->children()[1])->value = 42;
    const int appliesBefore = asLabel(root->children()[1])->applyCount;

    // Reverse the order.
    const Element reordered = ElementAccess::make(
        Panel::typeTag(),
        "root",
        0,
        {labelElement("c", "c", 20), labelElement("b", "b", 20), labelElement("a", "a", 20)},
        nullptr);
    const ReconcileStats stats = reconciler.reconcile(reordered, *root);
    CHECK(stats.mounted == 0);
    CHECK(stats.unmounted == 0);
    CHECK(stats.reused == 3);
    CHECK(stats.moved == 2);

    REQUIRE(root->children().size() == 3);
    CHECK(root->children()[0].get() == widgetC);
    CHECK(root->children()[1].get() == widgetB);
    CHECK(root->children()[2].get() == widgetA);
    // State and version tracking moved with the widget.
    CHECK(asLabel(root->children()[1])->value == 42);
    CHECK(asLabel(root->children()[1])->applyCount == appliesBefore);
}

TEST_CASE("Removing a branch releases it", "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);

    const Element initial =
        ElementAccess::make(Panel::typeTag(),
                            {},
                            0,
                            {labelElement("keep", "keep", 30), labelElement("gone", "gone", 30)},
                            nullptr);
    const Ref<Widget> root = reconciler.mount(initial, dispatcher);
    REQUIRE(root->children().size() == 2);

    Ref<Widget> removed = root->children()[1];
    REQUIRE(removed->refCount() == 2); // the test and the parent

    const Element trimmed =
        ElementAccess::make(Panel::typeTag(), {}, 0, {labelElement("keep", "keep", 30)}, nullptr);
    const ReconcileStats stats = reconciler.reconcile(trimmed, *root);
    CHECK(stats.unmounted == 1);
    CHECK(stats.mounted == 0);
    CHECK(stats.reused == 1);
    REQUIRE(root->children().size() == 1);
    // Only the local handle keeps the removed branch alive.
    CHECK(removed->refCount() == 1);
    CHECK(removed->parent() == nullptr);
}

TEST_CASE("A different type under the same key is remounted", "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);

    const Element initial =
        ElementAccess::make(Panel::typeTag(), {}, 0, {labelElement("label", "slot", 40)}, nullptr);
    const Ref<Widget> root = reconciler.mount(initial, dispatcher);
    Widget* const label = root->children()[0].get();

    auto badge = ElementAccess::make(Badge::typeTag(), "slot", 0, {}, nullptr);
    const ReconcileStats stats =
        reconciler.reconcile(ElementAccess::make(Panel::typeTag(), {}, 0, {badge}, nullptr), *root);
    CHECK(stats.mounted == 1);
    CHECK(stats.unmounted == 1);
    CHECK(stats.reused == 0);
    REQUIRE(root->children().size() == 1);
    CHECK(root->children()[0].get() != label);
    CHECK(root->children()[0]->typeId() == Badge::typeTag());
}

TEST_CASE("Unkeyed children match by type and position", "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);

    const Element initial =
        ElementAccess::make(Panel::typeTag(),
                            {},
                            0,
                            {labelElement("one", {}, 50),
                             labelElement("two", {}, 50),
                             ElementAccess::make(Badge::typeTag(), {}, 0, {}, nullptr)},
                            nullptr);
    const Ref<Widget> root = reconciler.mount(initial, dispatcher);
    REQUIRE(root->children().size() == 3);

    const Element same =
        ElementAccess::make(Panel::typeTag(),
                            {},
                            0,
                            {labelElement("one", {}, 50),
                             labelElement("two", {}, 50),
                             ElementAccess::make(Badge::typeTag(), {}, 0, {}, nullptr)},
                            nullptr);
    const ReconcileStats stats = reconciler.reconcile(same, *root);
    CHECK(stats.mounted == 0);
    CHECK(stats.unmounted == 0);
    CHECK(stats.reused == 3);
}

TEST_CASE("Components rebuild from their own build function", "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);

    const Element element = ElementAccess::make(Ticker::typeTag(), "ticker", 0, {}, nullptr);
    const Ref<Widget> root = reconciler.mount(element, dispatcher);
    REQUIRE(root != nullptr);
    auto* ticker = dynamic_cast<Ticker*>(root.get());
    REQUIRE(ticker != nullptr);
    REQUIRE(root->children().size() == 1);
    const Label* label = asLabel(root->children()[0]);
    REQUIRE(label != nullptr);
    CHECK(label->text() == "0");

    const Element same = ElementAccess::make(Ticker::typeTag(), "ticker", 0, {}, nullptr);
    const ReconcileStats unchanged = reconciler.reconcile(same, *root);
    CHECK(unchanged.mounted == 0);
    CHECK(unchanged.updated == 0);
    CHECK_FALSE(ticker->rebuildRequested());

    // A state change asks for a rebuild, which produces a new child payload.
    ticker->counter = 7;
    ticker->setState([] {});
    CHECK(ticker->rebuildRequested());
    const ReconcileStats rebuilt = reconciler.reconcile(same, *root);
    CHECK_FALSE(ticker->rebuildRequested());
    CHECK(rebuilt.mounted == 0);
    CHECK(rebuilt.updated == 1);
    REQUIRE(root->children().size() == 1);
    CHECK(asLabel(root->children()[0])->text() == "7");
}

TEST_CASE("Loading propagates to mounted components", "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);

    const Element tree =
        ElementAccess::make(Panel::typeTag(),
                            "root",
                            0,
                            {ElementAccess::make(Ticker::typeTag(), "first", 0, {}, nullptr)},
                            nullptr);
    const Ref<Widget> root = reconciler.mount(tree, dispatcher);
    auto* first = dynamic_cast<Ticker*>(root->children()[0].get());
    REQUIRE(first != nullptr);
    CHECK(first->mountCount == 0); // not loaded yet

    // Mark the tree loaded the way a window would, then insert one more component.
    jewel::detail::WidgetAccess::setLoaded(*root, true);
    jewel::detail::WidgetAccess::setLoaded(*first, true);
    jewel::detail::ComponentAccess::notifyMounted(*first);
    CHECK(first->mountCount == 1);

    const Element grown =
        ElementAccess::make(Panel::typeTag(),
                            "root",
                            0,
                            {ElementAccess::make(Ticker::typeTag(), "first", 0, {}, nullptr),
                             ElementAccess::make(Ticker::typeTag(), "second", 0, {}, nullptr)},
                            nullptr);
    reconciler.reconcile(grown, *root);
    REQUIRE(root->children().size() == 2);
    Ref<Widget> secondWidget = root->children()[1];
    auto* second = dynamic_cast<Ticker*>(secondWidget.get());
    REQUIRE(second != nullptr);
    CHECK(second->mountCount == 1);
    CHECK(second->isLoaded());

    // Dropping the second component unmounts it.
    const Element shrunk =
        ElementAccess::make(Panel::typeTag(),
                            "root",
                            0,
                            {ElementAccess::make(Ticker::typeTag(), "first", 0, {}, nullptr)},
                            nullptr);
    reconciler.reconcile(shrunk, *root);
    CHECK(second->unmountCount == 1);
    CHECK_FALSE(second->isLoaded());
    CHECK(first->unmountCount == 0);
}

TEST_CASE("Unknown element types are skipped", "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);

    struct Unregistered : Widget {
        explicit Unregistered(Dispatcher& dispatcher) : Widget(dispatcher) {}

        static TypeId typeTag() noexcept { return typeIdOf<Unregistered>(); }

        TypeId typeId() const noexcept override { return typeTag(); }
    };

    const Element tree =
        ElementAccess::make(Panel::typeTag(),
                            {},
                            0,
                            {ElementAccess::make(Unregistered::typeTag(), {}, 0, {}, nullptr),
                             labelElement("kept", {}, 0)},
                            nullptr);
    const Ref<Widget> root = reconciler.mount(tree, dispatcher);
    REQUIRE(root != nullptr);
    // The unknown child is dropped, the known one still mounts.
    REQUIRE(root->children().size() == 1);
    CHECK(root->children()[0]->typeId() == Label::typeTag());
    CHECK(reconciler.stats().mounted == 2);
}
