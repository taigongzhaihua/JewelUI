// The property foundation (design 05 §3.4): one key, one write path. A chained setter,
// an Element value and a Binding<T> have to end in the same place, notify the same
// observers, and stop observing when the widget leaves the tree.

#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/controls/toggle_switch.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/panel.hpp>
#include <jewel/ui/property_key.hpp>

#include <catch_amalgamated.hpp>

#include "ui/reconciler.hpp"

using jewel::Border;
using jewel::Brush;
using jewel::Column;
using jewel::CornerRadii;
using jewel::Dispatcher;
using jewel::Element;
using jewel::Property;
using jewel::Rect;
using jewel::rectShape;
using jewel::Ref;
using jewel::Size;
using jewel::SolidBrush;
using jewel::StrokeStyle;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

Ref<Widget> mount(const Element& element, Dispatcher& dispatcher) {
    Reconciler reconciler;
    Ref<Widget> widget = reconciler.mount(element, dispatcher);
    REQUIRE(widget);
    return widget;
}

Brush colour(std::uint32_t argb) {
    return SolidBrush{jewel::Color::fromArgb(argb)};
}

} // namespace

TEST_CASE("A builder emits its properties on the element it produces", "[property]") {
    // The builder stores the value, `operator Element` snapshots it through the key,
    // and the reconciler writes it back into the mounted widget.
    const Element element =
        Border().cornerRadius(CornerRadii{4.0f, 8.0f, 0.0f, 12.0f}).background(colour(0xFF112233));

    Dispatcher dispatcher;
    Ref<Widget> mounted = mount(element, dispatcher);
    auto* border = dynamic_cast<Border*>(mounted.get());
    REQUIRE(border != nullptr);
    CHECK(border->cornerRadius() == CornerRadii{4.0f, 8.0f, 0.0f, 12.0f});
    REQUIRE(border->background().asSolid() != nullptr);
    CHECK(border->background().asSolid()->color == jewel::Color::fromArgb(0xFF112233));
}

TEST_CASE("An element property value goes through the key", "[property]") {
    const Element element = Element(Border()).withProperty(Border::CornerRadiusKey,
                                                           CornerRadii::uniform(6.0f));

    Dispatcher dispatcher;
    Ref<Widget> mounted = mount(element, dispatcher);
    auto* border = dynamic_cast<Border*>(mounted.get());
    REQUIRE(border != nullptr);
    CHECK(border->cornerRadius() == CornerRadii::uniform(6.0f));
    // Reading through the key is the same value the accessor reports.
    CHECK(mounted->getProperty(Border::CornerRadiusKey) == CornerRadii::uniform(6.0f));
}

TEST_CASE("A binding pushes its value and follows the source", "[property]") {
    Property<Brush> source{colour(0xFF00FF00)};
    const Element element =
        Element(Border()).withBinding(Border::BackgroundKey, jewel::bind(source));

    Dispatcher dispatcher;
    Ref<Widget> mounted = mount(element, dispatcher);
    auto* border = dynamic_cast<Border*>(mounted.get());
    REQUIRE(border != nullptr);
    REQUIRE(border->background().asSolid() != nullptr);
    CHECK(border->background().asSolid()->color == jewel::Color::fromArgb(0xFF00FF00));

    source.set(colour(0xFFFF0000));
    REQUIRE(border->background().asSolid() != nullptr);
    CHECK(border->background().asSolid()->color == jewel::Color::fromArgb(0xFFFF0000));
}

TEST_CASE("Rebinding a key replaces the subscription instead of stacking it", "[property]") {
    Property<Brush> first{colour(0xFF0000FF)};
    Property<Brush> second{colour(0xFF00FFFF)};

    Dispatcher dispatcher;
    auto border = Ref<Border>(new Border(dispatcher));
    Ref<Widget> widget(border.get());
    widget->addRef();
    border->setProperty(Border::BackgroundKey, colour(0xFF0000FF));
    Reconciler reconciler;

    // Two reconciles of the same widget with different sources: the second binding
    // has to replace the first, not add to it.
    Element bound = Element(Border()).withBinding(Border::BackgroundKey, jewel::bind(first));
    reconciler.reconcile(bound, *widget);
    bound = Element(Border()).withBinding(Border::BackgroundKey, jewel::bind(second));
    reconciler.reconcile(bound, *widget);

    first.set(colour(0xFF112233));
    REQUIRE(border->background().asSolid() != nullptr);
    CHECK(border->background().asSolid()->color != jewel::Color::fromArgb(0xFF112233));

    second.set(colour(0xFF445566));
    REQUIRE(border->background().asSolid() != nullptr);
    CHECK(border->background().asSolid()->color == jewel::Color::fromArgb(0xFF445566));
}

TEST_CASE("Leaving the tree drops the binding", "[property]") {
    Property<Brush> source{colour(0xFF010203)};

    Dispatcher dispatcher;
    auto column = Ref<Column>(new Column(dispatcher));
    Ref<Widget> root(column.get());
    root->addRef();
    Reconciler reconciler;
    column->setChildren({});

    const Element child = Element(Border()).withBinding(Border::BackgroundKey,
                                                        jewel::bind(source));
    reconciler.reconcile(Column().children({child}), *root);
    REQUIRE(column->children().size() == 1);

    // Unmounting clears subscriptions: a later write must not reach the dead widget.
    reconciler.reconcile(Column().children({}), *root);
    CHECK(column->children().empty());
    CHECK_NOTHROW(source.set(colour(0xFF0A0B0C)));
}

TEST_CASE("Observers hear real changes once, whichever path wrote them", "[property]") {
    Dispatcher dispatcher;
    auto border = Ref<Border>(new Border(dispatcher));
    Ref<Widget> widget(border.get());
    widget->addRef();

    int notifications = 0;
    CornerRadii last;
    const jewel::Subscription subscription =
        widget->observeProperty(Border::CornerRadiusKey, [&](const CornerRadii& value) {
            ++notifications;
            last = value;
        });

    // A chained setter writes through the same key.
    border->cornerRadius(4.0f);
    CHECK(notifications == 1);
    CHECK(last == CornerRadii::uniform(4.0f));

    // Writing the same value again changes nothing and must stay silent.
    border->cornerRadius(4.0f);
    CHECK(notifications == 1);

    // A declarative value writes through the key as well.
    widget->setProperty(Border::CornerRadiusKey, CornerRadii::uniform(9.0f));
    CHECK(notifications == 2);
    CHECK(last == CornerRadii::uniform(9.0f));
}

TEST_CASE("A TwoWay binding writes control changes back to the source", "[property]") {
    Property<CornerRadii> source{CornerRadii::uniform(2.0f)};

    Dispatcher dispatcher;
    auto border = Ref<Border>(new Border(dispatcher));
    Ref<Widget> widget(border.get());
    widget->addRef();

    Reconciler reconciler;
    reconciler.reconcile(
        Element(Border()).withBinding(Border::CornerRadiusKey, jewel::bindTwoWay(source)),
        *widget);

    // Source -> control on mount.
    CHECK(border->cornerRadius() == CornerRadii::uniform(2.0f));

    // Control -> source: the second subscription a writable binding installs.
    border->cornerRadius(10.0f);
    CHECK(source.get() == CornerRadii::uniform(10.0f));
}

TEST_CASE("Control data properties are keys, so elements carry them", "[property]") {
    const Element tree = Column().children({
        jewel::Button("Save"),
        jewel::TextBox().text("typed"),
        jewel::ToggleSwitch().checked(true),
    });

    Dispatcher dispatcher;
    Ref<Widget> mounted = mount(tree, dispatcher);
    auto* column = dynamic_cast<Column*>(mounted.get());
    REQUIRE(column != nullptr);
    REQUIRE(column->children().size() == 3);

    auto* button = dynamic_cast<jewel::Button*>(column->children()[0].get());
    auto* box = dynamic_cast<jewel::TextBox*>(column->children()[1].get());
    auto* toggle = dynamic_cast<jewel::ToggleSwitch*>(column->children()[2].get());
    REQUIRE(button != nullptr);
    REQUIRE(box != nullptr);
    REQUIRE(toggle != nullptr);
    CHECK(button->text() == "Save");
    CHECK(box->text() == "typed");
    CHECK(toggle->isChecked());
    // Reading through the keys gives the same values.
    CHECK(column->children()[0]->getProperty(jewel::Button::TextKey) == "Save");
    CHECK(column->children()[1]->getProperty(jewel::TextBox::TextKey) == "typed");
    CHECK(column->children()[2]->getProperty(jewel::ToggleSwitch::CheckedKey));
}