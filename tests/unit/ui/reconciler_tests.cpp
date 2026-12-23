#include <jewel/ui/component.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/properties.hpp>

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

// 标签的属性快照；协调器会把它交回 `applyElement`。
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

// 用于检查重建、挂载与卸载通知的组件。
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

// 带子元素、没有属性负载的元素。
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

TEST_CASE("Repeated immutable tables stop comparing stable values and reset on replacement",
          "[reconciler]") {
    static int comparisons = 0;
    struct Counted {
        int value;
        bool operator==(const Counted& other) const {
            ++comparisons;
            return value == other.value;
        }
    };
    static const jewel::PropertyDescriptor<Counted> key{
        "Panel.Counted",
        [](Widget& widget, const Counted& entry) {
            widget.zIndex(entry.value);
            return false;
        },
        [](const Widget& widget) { return Counted{widget.zIndex()}; },
        &jewel::detail::bindPropertyThrough<Counted>, jewel::Invalidation::None};
    Dispatcher dispatcher;
    auto registry = makeRegistry();
    Reconciler reconciler(registry);
    const auto counted = [](int value) {
        std::vector<jewel::PropertyEntry> entries;
        jewel::addProperty(entries, key, Counted{value});
        return ElementAccess::make(Panel::typeTag(), {}, 0, {}, nullptr, std::move(entries));
    };
    const Element first = counted(3);
    auto panel = reconciler.mount(first, dispatcher);
    REQUIRE(panel);
    reconciler.reconcile(first, *panel);
    const int warm = comparisons;
    panel->zIndex(7);
    reconciler.reconcile(first | jewel::properties::Part << "PART_Test", *panel);
    CHECK(comparisons == warm);
    CHECK(panel->zIndex() == 7);
    reconciler.reconcile(counted(9), *panel);
    CHECK(panel->zIndex() == 9);
    reconciler.reconcile(first, *panel);
    CHECK(panel->zIndex() == 3);
}

TEST_CASE("Property matching uses the last prior key across reordered and large tables",
          "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);
    std::vector<jewel::PropertyEntry> previous;
    jewel::addProperty(previous, Widget::OpacityProperty, 0.25f);
    SECTION("small table") {
        jewel::addProperty(previous, Widget::ZIndexProperty, 2);
    }
    SECTION("large custom table") {
        for (int i = 0; i < 300; ++i) {
            jewel::addProperty(previous, Widget::ZIndexProperty, i);
        }
    }
    jewel::addProperty(previous, Widget::OpacityProperty, 0.75f);
    auto root = reconciler.mount(
        ElementAccess::make(Panel::typeTag(), {}, 0, {}, nullptr, std::move(previous)), dispatcher);
    REQUIRE(root);
    REQUIRE(root->opacity() == 0.75f);
    const int declaredIndex = root->zIndex();
    root->zIndex(42);
    const jewel::Element next = ElementAccess::make(Panel::typeTag(), {}, 0, {}, nullptr)
                          | jewel::properties::Opacity << 0.25f
                          | jewel::properties::ZIndex << declaredIndex;
    reconciler.reconcile(next, *root);
    CHECK(root->opacity() == 0.25f);
    CHECK(root->zIndex() == 42);
    root->opacity(0.5f);
    const jewel::Element reordered = ElementAccess::make(Panel::typeTag(), {}, 0, {}, nullptr)
                               | jewel::properties::ZIndex << 7
                               | jewel::properties::Opacity << 0.25f;
    reconciler.reconcile(reordered, *root);
    CHECK(root->opacity() == 0.5f);
    CHECK(root->zIndex() == 7);
}

TEST_CASE("Duplicate declarations keep only the last write in its original order",
          "[reconciler]") {
    Dispatcher dispatcher;
    auto registry = makeRegistry();
    Reconciler reconciler(registry);
    std::vector<jewel::PropertyEntry> entries;
    jewel::addProperty(entries, Widget::OpacityProperty, 0.25f);
    jewel::addProperty(entries, Widget::ZIndexProperty, 7);
    jewel::addProperty(entries, Widget::OpacityProperty, 0.75f);
    const auto element = ElementAccess::make(Panel::typeTag(), {}, 0, {}, nullptr, std::move(entries));
    auto root = reconciler.mount(element, dispatcher);
    REQUIRE(root);
    CHECK(root->opacity() == 0.75f);
    reconciler.reconcile(element, *root);
    CHECK(root->opacity() == 0.75f);
    root->opacity(0.5f);
    reconciler.reconcile(element, *root);
    CHECK(root->opacity() == 0.5f);
    const jewel::Element changed = element | jewel::properties::Opacity << 0.125f;
    reconciler.reconcile(changed, *root);
    CHECK(root->opacity() == 0.125f);
    auto fresh = reconciler.mount(changed, dispatcher);
    REQUIRE(fresh);
    CHECK(fresh->opacity() == 0.125f);
    reconciler.reconcile(element, *root);
    CHECK(root->opacity() == 0.75f);
    const auto table = ElementAccess::properties(element);
    REQUIRE(table.size() == 2);
    CHECK(table[0].key == &Widget::ZIndexProperty);
    CHECK(table[1].key == &Widget::OpacityProperty);
}

TEST_CASE("Dense property tables resolve reordered keys and a missing key at the index limit",
          "[reconciler]") {
    Dispatcher dispatcher;
    auto registry = makeRegistry();
    Reconciler reconciler(registry);
    const int count = GENERATE(64, 65, 255, 256);
    std::vector<std::unique_ptr<jewel::PropertyDescriptor<int>>> keys;
    std::vector<jewel::PropertyEntry> entries;
    for (int i = 0; i < count; ++i) {
        keys.push_back(std::make_unique<jewel::PropertyDescriptor<int>>(
            "Panel.Value", [](Widget& panel, const int& value) {
                panel.zIndex(value);
                return false;
            }, [](const Widget& panel) { return panel.zIndex(); },
            &jewel::detail::bindPropertyThrough<int>, jewel::Invalidation::None));
        jewel::addProperty(entries, *keys.back(), i);
    }
    jewel::addProperty(entries, *keys.front(), 300);
    const auto repeated = ElementAccess::make(Panel::typeTag(), {}, 0, {}, nullptr, std::move(entries));
    auto root = reconciler.mount(repeated, dispatcher);
    REQUIRE(root);
    CHECK(root->zIndex() == 300);
    reconciler.reconcile(repeated, *root);
    CHECK(root->zIndex() == 300);
    root->zIndex(500);
    reconciler.reconcile(repeated, *root);
    CHECK(root->zIndex() == 500);
    std::vector<jewel::PropertyEntry> next;
    for (int i = count - 1; i >= 0; --i) {
        jewel::addProperty(next, *keys[i], i == 0 ? 300 : i);
    }
    jewel::addProperty(next, Widget::OpacityProperty, 0.25f);
    reconciler.reconcile(
        ElementAccess::make(Panel::typeTag(), {}, 0, {}, nullptr, std::move(next)), *root);
    CHECK(root->zIndex() == 500);
    CHECK(root->opacity() == 0.25f);
}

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
    // 挂载时应用一次负载。
    CHECK(first->applyCount == 1);

    const Label* second = asLabel(root->children()[1]);
    REQUIRE(second != nullptr);
    CHECK(second->text() == "second");

    // 挂载后的树尚未加载：没有挂到任何窗口上。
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
    // 三个子控件，加上组里嵌套的那个标签。
    CHECK(stats.reused == 4);
    CHECK_FALSE(stats.changed());

    REQUIRE(root->children().size() == 3);
    for (std::size_t index = 0; index < before.size(); ++index) {
        CHECK(root->children()[index].get() == before[index]);
    }
    // 复用了同一份不可变载荷，因此没有再次应用。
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

    // 类型相同、键相同，版本与负载是新的。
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
    // 必须在重排后保留的局部状态。
    asLabel(root->children()[1])->value = 42;
    const int appliesBefore = asLabel(root->children()[1])->applyCount;

    // 只颠倒顺序，不给每项创建新的行为快照。
    const Element reordered = ElementAccess::make(
        Panel::typeTag(),
        "root",
        0,
        {initial.children()[2], initial.children()[1], initial.children()[0]},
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
    // 状态与载荷身份跟踪随控件一起移动。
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
    REQUIRE(removed->refCount() == 2); // 测试与父控件各持一份

    const Element trimmed =
        ElementAccess::make(Panel::typeTag(), {}, 0, {labelElement("keep", "keep", 30)}, nullptr);
    const ReconcileStats stats = reconciler.reconcile(trimmed, *root);
    CHECK(stats.unmounted == 1);
    CHECK(stats.mounted == 0);
    CHECK(stats.reused == 1);
    REQUIRE(root->children().size() == 1);
    // 只有本地句柄还在维持被移除分支的存活。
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

TEST_CASE("Unkeyed siblings cannot inherit state from a removed key", "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);
    const Element initial = ElementAccess::make(
        Panel::typeTag(), {}, 0, {labelElement("a", "a", 1), labelElement("b", {}, 1)}, nullptr);
    const auto root = reconciler.mount(initial, dispatcher);
    REQUIRE(root->children().size() == 2);
    const auto unkeyed = root->children()[1];
    asLabel(unkeyed)->value = 42;
    const auto stats = reconciler.reconcile(group(initial.children()[1]), *root);
    REQUIRE(root->children().size() == 1);
    CHECK(root->children()[0] == unkeyed);
    CHECK(root->children()[0]->key().empty());
    CHECK(asLabel(root->children()[0])->value == 42);
    CHECK(stats.unmounted == 1);
    CHECK(stats.moved == 0);
}

TEST_CASE("Duplicate keys cannot reuse the same sibling twice", "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);
    const Element tree = ElementAccess::make(
        Panel::typeTag(), {}, 0, {labelElement("a", "x", 1), labelElement("b", "x", 1)}, nullptr);
    const auto root = reconciler.mount(tree, dispatcher);
    REQUIRE(root->children().size() == 2);
    const auto first = root->children()[0];
    const auto second = root->children()[1];
    const auto stats = reconciler.reconcile(tree, *root);
    REQUIRE(root->children().size() == 2);
    CHECK(root->children()[0] == first);
    CHECK(root->children()[1] != first);
    CHECK(root->children()[1] != second);
    CHECK(stats.reused == 1);
    CHECK(stats.mounted == 1);
    CHECK(stats.unmounted == 1);
}

TEST_CASE("Movement counts ignore inserts and removals around a partial reorder", "[reconciler]") {
    Dispatcher dispatcher;
    WidgetFactoryRegistry registry = makeRegistry();
    Reconciler reconciler(registry);
    const auto tree = [](std::string keys) {
        std::vector<Element> labels;
        for (char key : keys) {
            labels.push_back(labelElement({}, std::string(1, key), 1));
        }
        return ElementAccess::make(Panel::typeTag(), {}, 0, std::move(labels), nullptr);
    };
    const auto root = reconciler.mount(tree("abcdef"), dispatcher);
    const auto stats = reconciler.reconcile(tree("xcarbdf"), *root);
    CHECK(stats.reused == 5);
    CHECK(stats.unmounted == 1);
    CHECK(stats.mounted == 2);
    CHECK(stats.moved == 1);
    CHECK(reconciler.reconcile(tree("acdf"), *root).moved == 1);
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

    // 状态变化会请求重建，从而产生新的子负载。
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
    CHECK(first->mountCount == 0); // 尚未加载

    // 按窗口的做法把树标记为已加载，然后再插入一个组件。
    jewel::detail::WidgetAccess::setLoaded(*root, true);
    jewel::detail::WidgetAccess::setLoaded(*root, true);
    CHECK(first->mountCount == 1);
    CHECK(first->children().front()->isLoaded());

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
    CHECK(first->mountCount == 1);
    CHECK(second->children().front()->isLoaded());

    // 移除第二个组件会卸载它。
    const Element shrunk =
        ElementAccess::make(Panel::typeTag(),
                            "root",
                            0,
                            {ElementAccess::make(Ticker::typeTag(), "first", 0, {}, nullptr)},
                            nullptr);
    reconciler.reconcile(shrunk, *root);
    CHECK(second->unmountCount == 1);
    CHECK_FALSE(second->isLoaded());
    CHECK_FALSE(second->children().front()->isLoaded());
    CHECK(first->unmountCount == 0);
    jewel::detail::WidgetAccess::setLoaded(*root, false);
    jewel::detail::WidgetAccess::setLoaded(*root, false);
    CHECK(first->unmountCount == 1);
    CHECK_FALSE(first->children().front()->isLoaded());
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
    // 未知的子控件被丢弃，已知的仍然挂载。
    REQUIRE(root->children().size() == 1);
    CHECK(root->children()[0]->typeId() == Label::typeTag());
    CHECK(reconciler.stats().mounted == 2);
}
