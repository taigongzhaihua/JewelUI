// 属性基础设施（设计 05 §3.4）：一个键、一条写入路径。链式设置器、
// `Element` 值与 `Binding<T>` 必须落到同一处、通知同一批观察者，
// 并在控件离开树时停止观察。

#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/core/result.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/badge.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/check_box.hpp>
#include <jewel/ui/controls/chip.hpp>
#include <jewel/ui/controls/frame.hpp>
#include <jewel/ui/controls/page.hpp>
#include <jewel/ui/controls/radio_button.hpp>
#include <jewel/ui/controls/progress_bar.hpp>
#include <jewel/ui/controls/slider.hpp>
#include <jewel/ui/controls/progress_ring.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/search_box.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/controls/toggle_button.hpp>
#include <jewel/ui/controls/toggle_switch.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/wrap.hpp>
#include <jewel/ui/layout.hpp>
#include <jewel/ui/panel.hpp>
#include <jewel/ui/properties.hpp>
#include <jewel/ui/property_descriptor.hpp>
#include <jewel/ui/tooltip_service.hpp>

#include <catch_amalgamated.hpp>
#include <thread>

#include "ui/element_internal.hpp"
#include "ui/reconciler.hpp"
#include "ui/widget_internal.hpp"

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
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

namespace p = jewel::properties;

struct CaptionButton : jewel::Button {
    static inline constexpr auto& CaptionProperty = TextProperty;
};
JEWEL_PROPERTY_SELECTOR(Caption)

struct RatingControl : jewel::Control {
    RatingControl() = default;
    explicit RatingControl(Dispatcher& dispatcher) : Control(dispatcher) {}
    JEWEL_CONTROL(RatingControl, jewel::Control, RatingProperty, StarCountProperty, AllowHalfProperty)
    JEWEL_PROPERTY(float, Rating, 0.0f, Paint)
    JEWEL_PROPERTY(int, StarCount, 5, Measure)
    JEWEL_PROPERTY(bool, AllowHalf, false, Paint)
    JEWEL_EVENT(RatingChanged, float)
    JEWEL_EVENTS(&RatingControl::jewelRatingChanged)

    void choose(float value) {
        setProperty(RatingProperty, value);
        raiseRatingChanged(value);
    }
};
JEWEL_PROPERTY_SELECTOR(Rating)
JEWEL_PROPERTY_SELECTOR(StarCount)
JEWEL_PROPERTY_SELECTOR(AllowHalf)
JEWEL_EVENT_SELECTOR(RatingChanged)

struct DerivedRating : RatingControl {};
static_assert(!jewel::detail::SparseControl<DerivedRating>);

struct NamedRating : RatingControl {
    NamedRating() = default;
    explicit NamedRating(Dispatcher& dispatcher) : RatingControl(dispatcher) {}
    JEWEL_CONTROL(NamedRating, RatingControl, TextProperty)
    JEWEL_PROPERTY(std::string, Text, {}, Measure)
};

template <class C, class Assignment>
concept AcceptsProperty = requires(C&& widget, Assignment assignment) {
    std::forward<C>(widget) | assignment;
};

template <class Key>
concept AcceptsTemporaryKey = requires { std::declval<Key&&>() << 1; };

static_assert(!AcceptsTemporaryKey<jewel::AttachedProperty<int>>);
static_assert(!AcceptsProperty<RatingControl, decltype(Rating << "wrong")>);
static_assert(!AcceptsProperty<jewel::Button, decltype(Rating << 1.0f)>);
static_assert(!AcceptsProperty<RatingControl, decltype(OnRatingChanged << [] {})>);
static_assert(!AcceptsTemporaryKey<jewel::DecorationProperty<int>>);
static_assert(!AcceptsProperty<jewel::Button, decltype(Caption << "Save")>);
static_assert(!AcceptsProperty<jewel::Button, decltype(p::Text << nullptr)>);
static_assert(!AcceptsProperty<jewel::Button, decltype(p::Value << 1.0f)>);
static_assert(!AcceptsProperty<jewel::Button, decltype(p::Enabled << "false")>);
static_assert(!AcceptsProperty<jewel::Slider, decltype(p::Value << "wrong")>);
static_assert(!AcceptsProperty<jewel::Button&, decltype(p::Text << "Save")>);
static_assert(!AcceptsProperty<Element, decltype(p::Text << "Save")>);
static_assert(!AcceptsProperty<Element, decltype(p::OnClick << [](const jewel::RoutedEventArgs&) {})>);
static_assert(!AcceptsProperty<Element, decltype(p::Enabled << true)>);
static_assert(!AcceptsProperty<decltype(std::declval<Element>() | p::Key << "a"), decltype(p::Text << "x")>);
static_assert(!AcceptsProperty<jewel::Button, decltype(p::OnClick << [] {})>);
static_assert(!AcceptsProperty<Border, decltype(p::OnClick << [](const jewel::RoutedEventArgs&) {})>);
static_assert(!AcceptsProperty<jewel::Slider, decltype(p::OnValueChanged << [](float, float) {})>);
static_assert(!std::is_reference_v<decltype(jewel::Button() | p::Text << "Save")>);
static_assert(!std::is_reference_v<decltype(Column() | p::Children << jewel::Elements{})>);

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

TEST_CASE("External control declarations share sparse defaults and restore bindings and events", "[property]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Property<float> source(3.5f);
    int original = 0;
    RatingControl builder;
    builder.onRatingChanged([&](float) { ++original; });
    const Element base = std::move(builder) | Rating << 1.0f | Rating << 4.5f | AllowHalf << true;
    const Element plain = RatingControl() | StarCount << 7;
    const auto& table = *jewel::detail::ElementAccess::get(base)->properties;
    REQUIRE(table.defaults);
    REQUIRE(table.defaults == jewel::detail::ElementAccess::get(plain)->properties->defaults);
    REQUIRE(table.entries.size() == 3);
    CHECK(table.entries[0].key == &RatingControl::RatingProperty);
    CHECK(table.entries[1].key == &RatingControl::StarCountProperty);
    CHECK(table.entries[2].key == &RatingControl::AllowHalfProperty);
    const auto root = reconciler.mount(base, dispatcher);
    REQUIRE(root);
    auto& rating = dynamic_cast<RatingControl&>(*root);
    CHECK(rating.getProperty(RatingControl::RatingProperty) == 4.5f);
    CHECK(rating.getProperty(RatingControl::AllowHalfProperty));
    auto calls = std::make_shared<int>(0);
    std::weak_ptr<int> lifetime = calls;
    reconciler.reconcile(base | jewel::as<RatingControl> | Rating << jewel::bind(source)
                              | OnRatingChanged << [calls](float) { ++*calls; }, *root);
    CHECK(rating.getProperty(RatingControl::RatingProperty) == 3.5f);
    source.set(2.0f);
    CHECK(rating.getProperty(RatingControl::RatingProperty) == 2.0f);
    rating.choose(3.0f);
    CHECK(*calls == 1);
    CHECK(original == 0);
    calls.reset();
    reconciler.reconcile(base, *root);
    CHECK(lifetime.expired());
    source.set(5.0f);
    CHECK(rating.getProperty(RatingControl::RatingProperty) == 4.5f);
    rating.choose(2.0f);
    CHECK(original == 1);
    reconciler.reconcile(plain, *root);
    CHECK(rating.getProperty(RatingControl::RatingProperty) == 0.0f);
    CHECK_FALSE(rating.getProperty(RatingControl::AllowHalfProperty));
    CHECK(rating.getProperty(RatingControl::StarCountProperty) == 7);
    rating.choose(1.0f);
    CHECK(original == 1);
    reconciler.reconcile(Element(RatingControl{}), *root);
    CHECK(rating.getProperty(RatingControl::StarCountProperty) == 5);
}

TEST_CASE("Derived control pipes preserve inherited builder values and reuse short names", "[property]") {
    Dispatcher dispatcher;
    NamedRating builder;
    builder.setProperty(RatingControl::RatingProperty, 2.5f);
    const Element named = std::move(builder) | p::Text << "Quality";
    const auto root = mount(named, dispatcher);
    auto& rating = dynamic_cast<NamedRating&>(*root);
    CHECK(rating.getProperty(RatingControl::RatingProperty) == 2.5f);
    CHECK(rating.getProperty(NamedRating::TextProperty) == "Quality");
}

TEST_CASE("Border overrides inherit untouched theme edges and release removed bindings", "[property]") {
    struct Probe : Border {
        using Border::resolveBorderStyle;
    };
    const auto red = colour(0xFFFF0000);
    const auto blue = colour(0xFF0000FF);
    jewel::BorderStyle token;
    token.top = {2.0f, red};
    token.top.cap = jewel::LineCap::Round;
    token.left = {3.0f, blue};
    Probe probe;
    probe.borderBrush(blue);
    auto resolved = probe.resolveBorderStyle(token);
    CHECK(resolved.top.width == 2.0f);
    CHECK(resolved.top.cap == jewel::LineCap::Round);
    CHECK(resolved.top.brush == blue);
    CHECK(resolved.bottom.width == 0.0f);
    CHECK(probe.resolveBorderStyle({}).top.width == 1.0f);
    probe.borderWidth(0.0f);
    CHECK(probe.resolveBorderStyle({}).isEmpty());
    probe.borderBrush(Brush{}).borderWidth(5.0f);
    resolved = probe.resolveBorderStyle(token);
    CHECK(resolved.top.brush == red);
    CHECK(resolved.left.brush == blue);

    Dispatcher dispatcher;
    Reconciler reconciler;
    Property<float> limit(7.0f);
    const auto base = Border() | p::BorderBrush << red | p::BorderThickness << 2.0f;
    const auto root = reconciler.mount(base | p::BorderMiterLimit << jewel::bind(limit), dispatcher);
    REQUIRE(root);
    CHECK(root->getProperty(Border::BorderThicknessProperty) == jewel::Thickness::all(2.0f));
    CHECK(root->getProperty(Border::BorderMiterLimitProperty) == 7.0f);
    limit.set(8.0f);
    CHECK(root->getProperty(Border::BorderMiterLimitProperty) == 8.0f);
    reconciler.reconcile(base, *root);
    limit.set(9.0f);
    CHECK_FALSE(root->hasAttached(Border::BorderMiterLimitProperty));
}

TEST_CASE("Erased elements restore exact hosts without mutating the shared snapshot", "[property]") {
    using jewel::Button;
    using jewel::as;
    Dispatcher dispatcher;
    Property<std::string> label(std::string("old"));
    int clicks = 0;
    const Element base = Button() | p::Text << jewel::bind(label)
        | p::OnClick << [&](const auto&) { ++clicks; };
    const Element renamed = base | p::Key << "copy" | p::Part << "PART_Button";
    CHECK(jewel::detail::ElementAccess::get(renamed)->properties ==
          jewel::detail::ElementAccess::get(base)->properties);
    CHECK(base.key().empty());
    CHECK(renamed.part() == "PART_Button");
    const auto draft = renamed | jewel::Grid::Row << 2 | p::MinWidth << 120.0f | as<Button>;
    const Element changed = draft | p::Text << "fixed" | p::OnCommand << [&] { clicks += 10; };
    const auto first = mount(draft, dispatcher);
    const auto second = mount(changed, dispatcher);
    label.set("new");
    CHECK(first->getProperty(Button::TextProperty) == "new");
    CHECK(second->getProperty(Button::TextProperty) == "fixed");
    CHECK(second->minWidth() == 120.0f);
    CHECK(jewel::Grid::row(*second) == 2);
    CHECK(changed.key() == "copy");
    dynamic_cast<Button&>(*first).performClick();
    dynamic_cast<Button&>(*second).performClick();
    CHECK(clicks == 11);

    const Element restored = base | as<Button> | p::Text << "other"
        | p::OnClick << [&](const auto&) { clicks += 100; };
    const auto third = mount(restored, dispatcher);
    dynamic_cast<Button&>(*third).performClick();
    CHECK(clicks == 111);
    CHECK_THROWS_AS(base | as<CaptionButton>, jewel::LogicError);
    CHECK_THROWS_AS(base | as<jewel::TextBlock>, jewel::LogicError);
    CHECK_THROWS_AS(Element(jewel::Chip()) | as<Button>, jewel::LogicError);
}

TEST_CASE("Element pipes preserve empty elements and internal child ownership", "[property]") {
    const Element missing = Element{} | p::Key << "unused" | p::OnCommand << [] {}
        | p::Children << jewel::Elements{Border()} | jewel::Grid::Row << 1;
    CHECK_FALSE(missing.isValid());
    CHECK_THROWS_AS(missing | jewel::as<jewel::Button>, jewel::LogicError);
    const Element search = jewel::SearchBox();
    const Element internal = search | p::Children << jewel::Elements{Border()};
    CHECK(internal.children().empty());
    const Element column = Column();
    const Element external = column | p::Children << jewel::Elements{Border()};
    CHECK(external.children().size() == 1);
    CHECK(column.children().empty());
}

TEST_CASE("Piped commands override the final chip action and restore independent events", "[property]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    std::string calls;
    const auto base = jewel::Chip()
        | p::OnClick << [&](const jewel::RoutedEventArgs&) { calls += 'C'; }
        | p::OnToggled << [&](bool) { calls += 'T'; };
    const auto action = base | p::OnCommand << [&] { calls += 'A'; };
    const Element filter = action | p::Variant << "filter";
    const auto root = reconciler.mount(filter, dispatcher);
    auto* chip = dynamic_cast<jewel::Chip*>(root.get());
    REQUIRE(chip);
    chip->performClick();
    CHECK(calls == "AC");
    calls.clear();
    reconciler.reconcile(action | p::OnClick << [&](const auto&) { calls += 'X'; }, *root);
    chip->performClick();
    CHECK(calls == "A");
    calls.clear();
    reconciler.reconcile(action | p::OnCommand << jewel::Command{} | p::Variant << "filter", *root);
    chip->performClick();
    CHECK(calls == "TC");
    calls.clear();
    reconciler.reconcile(filter, *root);
    reconciler.reconcile(base | p::Variant << "filter", *root);
    chip->performClick();
    CHECK(calls == "TC");
}

TEST_CASE("Event branches replace callbacks and release removed captures", "[property]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    int calls = 0;
    const auto base = CaptionButton() | p::OnClick << [&](const jewel::RoutedEventArgs& args) {
        CHECK(args.source == args.target);
        ++calls;
    };
    const auto root = reconciler.mount(base, dispatcher);
    auto* button = dynamic_cast<jewel::Button*>(root.get());
    REQUIRE(button);
    auto token = std::make_shared<int>(0);
    std::weak_ptr<int> weak = token;
    reconciler.reconcile(base | p::OnClick << [token](const auto&) { ++*token; }, *root);
    button->performClick();
    CHECK(*token == 1);
    CHECK(calls == 0);
    token.reset();
    reconciler.reconcile(base, *root);
    CHECK(weak.expired());
    button->performClick();
    CHECK(calls == 1);
    reconciler.reconcile(jewel::Button(), *root);
    button->performClick();
    CHECK(calls == 1);
}

TEST_CASE("Frame event removal restores the original builder callbacks", "[property]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    std::string calls;
    jewel::Frame builder;
    builder.onNavigated([&](auto&) { calls += 'B'; });
    const auto base = std::move(builder) | p::Key << "frame";
    const auto root = reconciler.mount(base | p::OnNavigating << [&](auto&) { calls += 'N'; }
        | p::OnNavigated << [&](auto&) { calls += 'D'; }, dispatcher);
    auto* frame = dynamic_cast<jewel::Frame*>(root.get());
    REQUIRE(frame);
    REQUIRE(frame->navigateTo(jewel::Page() | p::Key << "one"));
    CHECK(calls == "ND");
    reconciler.reconcile(base, *root);
    REQUIRE(frame->navigateTo(jewel::Page() | p::Key << "two"));
    CHECK(calls == "NDB");
}

TEST_CASE("Structural pipes own names and isolate key and part overrides", "[property]") {
    const auto key = [] {
        std::string local = "row outside small string storage";
        return p::Key << std::string_view(local);
    }();
    const auto base = jewel::Button() | key | p::Text << "Save" | p::Part << "PART_Label";
    const Element renamed = base | p::Part << "" | p::Key << "other";
    const Element original = base;
    CHECK(original.key() == "row outside small string storage");
    CHECK(original.part() == "PART_Label");
    CHECK(renamed.key() == "other");
    CHECK(renamed.part().empty());
    CHECK(jewel::detail::ElementAccess::get(original)->properties->size() ==
          jewel::detail::ElementAccess::properties(Element(jewel::Button())).size());
    const char* missing = nullptr;
    CHECK_THROWS_AS(p::Part << missing, jewel::LogicError);
}

TEST_CASE("Piped child keys preserve mounted identities when reordered", "[property]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const auto button = jewel::Button() | p::Part << "PART_Action";
    const Element a = button | p::Key << "a";
    const Element b = button | p::Key << "b";
    const auto list = Column() | p::Key << "actions" | p::Children << jewel::Elements{a, b};
    const auto root = reconciler.mount(list, dispatcher);
    REQUIRE(root);
    REQUIRE(root->children().size() == 2);
    const auto first = root->children()[0];
    const auto second = root->children()[1];
    reconciler.reconcile(list | p::Children << jewel::Elements{b, a}, *root);
    REQUIRE(root->children().size() == 2);
    CHECK(root->children()[0] == second);
    CHECK(root->children()[1] == first);
}

TEST_CASE("Pipe values use the declared slider range even when specified first", "[property]") {
    Dispatcher dispatcher;
    const auto base = jewel::Slider() | p::Value << 150.0f;
    const auto expanded = mount(base | p::Maximum << 200.0f, dispatcher);
    CHECK(expanded->getProperty(jewel::Slider::ValueProperty) == 150.0f);
    const auto original = mount(base, dispatcher);
    CHECK(original->getProperty(jewel::Slider::ValueProperty) == 100.0f);
}

TEST_CASE("Saved pipes own their values and can branch after the builder dies", "[property]") {
    Dispatcher dispatcher;
    auto make = [] {
        std::string text = "A label outside small string storage";
        return jewel::Button("initial") | p::Text << text.c_str() | p::MinWidth << 72.0f;
    };
    auto base = make();
    const Element original = base;
    const auto copy = base | p::Text << "copy" | jewel::Grid::Row << 2;
    const auto& tree = Column() | p::Children << jewel::Elements{base, copy};
    const auto root = mount(tree, dispatcher);
    REQUIRE(root->children().size() == 2);
    CHECK(root->children()[0]->getProperty(jewel::Button::TextProperty) == "A label outside small string storage");
    CHECK(root->children()[1]->getProperty(jewel::Button::TextProperty) == "copy");
    CHECK(root->children()[1]->minWidth() == 72.0f);
    CHECK(jewel::Grid::row(*root->children()[1]) == 2);
    CHECK_FALSE(mount(original, dispatcher)->hasAttached(jewel::Grid::Row));
}

TEST_CASE("Saved child declarations and custom selectors remain independent", "[property]") {
    Dispatcher dispatcher;
    const auto child = CaptionButton() | Caption << "original";
    const auto parent = Column() | p::Children << jewel::Elements{child};
    auto changed = parent | p::Children << jewel::Elements{child | Caption << "changed"};
    const auto second = mount(std::move(changed), dispatcher);
    const auto first = mount(parent, dispatcher);
    REQUIRE(first->children().size() == 1);
    REQUIRE(second->children().size() == 1);
    CHECK(first->children()[0]->getProperty(jewel::Button::TextProperty) == "original");
    CHECK(second->children()[0]->getProperty(jewel::Button::TextProperty) == "changed");
    const char* missing = nullptr;
    CHECK_THROWS_AS(jewel::Button() | p::Text << missing, jewel::LogicError);
}

TEST_CASE("A saved binding can be overridden without changing the original declaration", "[property]") {
    Dispatcher dispatcher;
    Property<std::string> label{std::string("first")};
    const auto bound = jewel::Button() | p::Text << jewel::bind(label);
    auto fixed = mount(bound | p::Text << "fixed", dispatcher);
    auto live = mount(bound, dispatcher);
    label.set("next");
    CHECK(fixed->getProperty(jewel::Button::TextProperty) == "fixed");
    CHECK(live->getProperty(jewel::Button::TextProperty) == "next");
}

TEST_CASE("Property pipes resolve inherited and same-name properties before freezing", "[property]") {
    using namespace jewel::properties;
    using jewel::Grid;
    using jewel::TooltipService;
    Dispatcher dispatcher;
    const Element tree = Column() | Spacing << 8.0f | Children << jewel::Elements{
        jewel::Button() | Text << "Save" | MinWidth << 120.0f | Enabled << false
            | Grid::Row << 1 | TooltipService::Text << "Help" | jewel::Badge::AttachedText << "3",
        jewel::TextBlock() | Text << "Title" | Opacity << 0.75f,
    };
    auto root = mount(tree, dispatcher);
    REQUIRE(root->children().size() == 2);
    CHECK(root->getProperty(Column::SpacingProperty) == 8.0f);
    const auto& button = *root->children()[0];
    CHECK(button.getProperty(jewel::Button::TextProperty) == "Save");
    CHECK(button.minWidth() == 120.0f);
    CHECK_FALSE(button.getProperty(jewel::Control::EnabledProperty));
    CHECK(button.getProperty(Grid::RowProperty) == 1);
    CHECK(button.getProperty(TooltipService::TextProperty) == "Help");
    CHECK(button.getProperty(jewel::Badge::AttachedTextProperty) == "3");
    const auto& label = *root->children()[1];
    CHECK(label.getProperty(jewel::TextBlock::TextProperty) == "Title");
    CHECK(label.opacity() == 0.75f);
    REQUIRE_THROWS_AS(jewel::Button(dispatcher) | Text << "live", jewel::LogicError);
}

TEST_CASE("Piped bindings subscribe at mount and the last assignment wins", "[property]") {
    Dispatcher dispatcher;
    Property<std::string> source{std::string("first")};
    Property<int> row{1};
    const Element bound = jewel::Button() | p::Text << "old" | p::Text << jewel::bindTwoWay(source)
        | jewel::Grid::Row << jewel::bind(row) | p::MinHeight << 40.0f;
    source.set("latest");
    auto button = mount(bound, dispatcher);
    CHECK(button->getProperty(jewel::Button::TextProperty) == "latest");
    CHECK(button->minHeight() == 40.0f);
    button->setProperty(jewel::Button::TextProperty, std::string("reverse"));
    CHECK(source.get() == "reverse");
    row.set(2);
    CHECK(button->getProperty(jewel::Grid::Row) == 2);
    const Element fixed = jewel::Button() | p::Text << jewel::bind(source) | p::Text << "fixed"
        | jewel::Grid::Row << jewel::bind(row) | jewel::Grid::Row << 0;
    Reconciler reconciler;
    reconciler.reconcile(fixed, *button);
    row.set(4);
    source.set("ignored");
    CHECK(button->getProperty(jewel::Button::TextProperty) == "fixed");
    CHECK(button->hasAttached(jewel::Grid::RowProperty));
    CHECK(button->getProperty(jewel::Grid::Row) == 0);
}

TEST_CASE("Bound and static decorations keep their pipe order", "[property]") {
    static const auto paint = +[](jewel::PaintContext&, const Widget&, const int&) {};
    static const jewel::DecorationProperty<int> first{"Test.First", 0, *paint};
    static const jewel::DecorationProperty<int> second{"Test.Second", 0, *paint};
    Property<int> source{1};
    const Element element = Border() | first << 0 | p::Opacity << 0.75f | second << 2
        | first << jewel::bind(source);
    const auto entries = jewel::detail::ElementAccess::properties(element);
    REQUIRE(entries.size() >= 2);
    CHECK(entries[entries.size() - 2].key == &first);
    CHECK(entries[entries.size() - 2].isBinding());
    CHECK(entries.back().key == &second);
}

TEST_CASE("Pipe overrides preserve custom entries on both sides of the snapshot index limit", "[property]") {
    Dispatcher dispatcher;
    const auto count = GENERATE(255u, 256u);
    const auto baseSize = jewel::detail::ElementAccess::properties(Element(Border())).size();
    REQUIRE(baseSize < count);
    std::vector<std::unique_ptr<jewel::AttachedProperty<int>>> keys;
    Border builder;
    for (std::size_t i = baseSize; i < count; ++i) {
        keys.push_back(std::make_unique<jewel::AttachedProperty<int>>("Test.Entry", 0, jewel::Invalidation::None));
        builder.setProperty(*keys.back(), 1);
    }
    const Element element = std::move(builder) | *keys.back() << 7 | jewel::Grid::Row << 3
        | p::Opacity << 0.5f | jewel::Grid::Row << 4;
    CHECK(jewel::detail::ElementAccess::properties(element).size() == count + 1);
    const auto root = mount(element, dispatcher);
    CHECK(root->getProperty(*keys.front()) == 1);
    CHECK(root->getProperty(*keys.back()) == 7);
    CHECK(root->opacity() == 0.5f);
    CHECK(jewel::Grid::row(*root) == 4);
}

TEST_CASE("Attached keys accept user types and distinguish equal names", "[property]") {
    struct Marker {
        std::string label;
        bool operator==(const Marker&) const = default;
    };
    static const jewel::AttachedProperty<Marker> first{
        "Test.Marker", {"default"}, jewel::Invalidation::Visual};
    static const jewel::AttachedProperty<Marker> second{
        "Test.Marker", {"other"}, jewel::Invalidation::Visual};
    Dispatcher dispatcher;
    const Element plain = Border();
    auto widget = mount(plain | first << Marker{"one"} | first << Marker{"two"},
                        dispatcher);
    CHECK(widget->getProperty(first).label == "two");
    CHECK(widget->getProperty(second).label == "other");
    const auto visual = widget->visualVersion();
    widget->clearAttached(first);
    CHECK(widget->visualVersion() == visual + 1);
    CHECK(widget->getProperty(first).label == "default");
}

TEST_CASE("Attached keys share binding, observation and declaration removal", "[property]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Property<int> row{2};
    const Element plain = Border();
    const jewel::Element bound = plain | jewel::Grid::Row << jewel::bindTwoWay(row);
    auto widget = mount(bound, dispatcher);
    CHECK(jewel::Grid::row(*widget) == 2);
    std::vector<int> changes;
    auto observer = widget->observeProperty(jewel::Grid::RowProperty,
                                             [&](int value) { changes.push_back(value); });
    jewel::Grid::column(*widget, 7);
    const auto measure = widget->measureVersion();
    row.set(3);
    CHECK(widget->measureVersion() == measure + 1);
    jewel::Grid::row(*widget, 4);
    CHECK(row.get() == 4);
    reconciler.reconcile(bound, *widget);
    reconciler.reconcile(plain, *widget);
    CHECK_FALSE(widget->hasAttached(jewel::Grid::RowProperty));
    CHECK(jewel::Grid::row(*widget) == 0);
    CHECK(row.get() == 4);
    CHECK(jewel::Grid::column(*widget) == 7);
    row.set(5);
    CHECK(changes == std::vector<int>{3, 4, 0});
}

TEST_CASE("Attached keys preserve typed snapshots and invalidate only their own channel", "[property]") {
    using jewel::Badge;
    using jewel::TooltipService;
    using Delay = std::chrono::milliseconds;
    Dispatcher dispatcher;
    auto widget = mount(Element(jewel::Button("Save")), dispatcher);
    const auto measure = widget->measureVersion();
    const auto paint = widget->paintVersion();
    jewel::detail::WidgetAccess::takeFrameRequest(*widget);
    widget->setProperty(TooltipService::ShowDelayProperty, Delay{16777217});
    CHECK_FALSE(jewel::detail::WidgetAccess::takeFrameRequest(*widget));
    CHECK(widget->paintVersion() == paint);
    widget->setProperty(Badge::AttachedTextProperty, std::string{});
    CHECK(widget->hasAttached(Badge::AttachedTextProperty));
    CHECK(widget->paintVersion() == paint + 1);
    widget->setProperty(Badge::AttachedTextProperty, std::string{});
    CHECK(widget->paintVersion() == paint + 1);
    const Element snapshot = *widget;
    widget->clearAttached(Badge::AttachedTextProperty);
    CHECK(widget->paintVersion() == paint + 2);
    CHECK(widget->measureVersion() == measure);
    auto copy = mount(snapshot, dispatcher);
    CHECK(copy->hasAttached(Badge::AttachedTextProperty));
    CHECK(TooltipService::optionsOf(*copy).showDelay == Delay{16777217});
}

TEST_CASE("A builder emits its properties on the element it produces", "[property]") {
    // 构建器保存值，`operator Element` 通过键对它做快照，协调器再把它写回
    // 已挂载的控件。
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

TEST_CASE("Control snapshots preserve and reset accessibility, focus and blur", "[property]") {
    Dispatcher dispatcher;
    jewel::Button prototype("Save");
    prototype.name("Save document").focusOnPress(true).blur(3.0f);
    const Element original = prototype;
    prototype.name("").focusOnPress(false).blur(0.0f);

    Ref<Widget> mounted = mount(original, dispatcher);
    auto* button = dynamic_cast<jewel::Button*>(mounted.get());
    REQUIRE(button != nullptr);
    CHECK(button->name() == "Save document");
    CHECK(button->isFocusOnPress());
    CHECK(button->blur() == 3.0f);

    Reconciler reconciler;
    reconciler.reconcile(Element(prototype), *button);
    CHECK(button->name().empty());
    CHECK_FALSE(button->isFocusOnPress());
    CHECK(button->blur() == 0.0f);
}

TEST_CASE("Stable declarations do not invalidate visuals for empty shapes", "[property]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const Element plain = jewel::Button("Save");
    auto widget = reconciler.mount(plain, dispatcher);
    REQUIRE(widget);
    const auto version = widget->propertyVersion();
    const auto visual = widget->visualVersion();
    reconciler.reconcile(plain, *widget);
    reconciler.reconcile(Element(jewel::Button("Save")), *widget);
    CHECK(widget->visualVersion() == visual);
    CHECK(widget->propertyVersion() == version);

    jewel::Button shaped("Save");
    shaped.clip(rectShape(Rect{0, 0, 10, 10})).hitTestShape(rectShape(Rect{0, 0, 8, 8}));
    reconciler.reconcile(Element(shaped), *widget);
    CHECK_FALSE(widget->clip().isEmpty());
    CHECK_FALSE(widget->hitTestShape().isEmpty());
    reconciler.reconcile(plain, *widget);
    CHECK(widget->clip().isEmpty());
    CHECK(widget->hitTestShape().isEmpty());
}

TEST_CASE("Ordinary button and slider pipes share defaults without dropping builder state", "[property]") {
    using jewel::detail::ElementAccess;
    Dispatcher dispatcher;
    Reconciler reconciler;
    int clicks = 0;
    jewel::Button builder("Save");
    builder.variant("outlined").onClick([&](const auto&) { ++clicks; });
    const Element button = std::move(builder) | p::Opacity << 0.25f;
    CHECK(ElementAccess::properties(button).size() < ElementAccess::properties(Element(jewel::Button())).size());
    auto root = mount(button, dispatcher);
    auto* save = dynamic_cast<jewel::Button*>(root.get());
    REQUIRE(save);
    CHECK(save->text() == "Save");
    CHECK(save->variant() == "outlined");
    save->performClick();
    CHECK(clicks == 1);
    const Element slider = jewel::Slider() | p::Value << 150.0f | p::Maximum << 200.0f;
    REQUIRE(ElementAccess::get(slider)->properties->defaults);
    auto range = mount(slider, dispatcher);
    REQUIRE(range);
    CHECK(range->getProperty(jewel::Slider::ValueProperty) == 150.0f);

    jewel::Button customized("Custom");
    customized.focusable(false);
    customized.hitTestVisible(false);
    customized.zIndex(7);
    customized.setProperty(jewel::Grid::RowProperty, 3);
    const Element passive = std::move(customized) | p::Opacity << 0.4f;
    reconciler.reconcile(passive, *save);
    CHECK_FALSE(save->hitTestVisible());
    CHECK_FALSE(save->isFocusable());
    CHECK(save->zIndex() == 7);
    CHECK(jewel::Grid::row(*save) == 3);
    reconciler.reconcile(button, *save);
    CHECK(save->hitTestVisible());
    CHECK(save->isFocusable());
    CHECK(save->zIndex() == 0);
    CHECK_FALSE(save->hasAttached(jewel::Grid::RowProperty));
}

TEST_CASE("Sparse text pipes distinguish control defaults from explicit base values", "[property]") {
    using jewel::detail::ElementAccess;
    Dispatcher dispatcher;
    Reconciler reconciler;
    SECTION("Labels can opt into input and return to passive defaults") {
        jewel::TextBlock builder("Label");
        builder.hitTestVisible(true);
        builder.focusable(true);
        builder.decorations({jewel::TextDecoration{}});
        const Element active = std::move(builder) | p::MaxLines << 2u;
        auto root = mount(active, dispatcher);
        auto* label = dynamic_cast<jewel::TextBlock*>(root.get());
        REQUIRE(label);
        CHECK(label->hitTestVisible());
        CHECK(label->isFocusable());
        CHECK(label->decorations().size() == 1);
        const Element passive = jewel::TextBlock("Label") | p::MaxLines << 1u;
        REQUIRE(ElementAccess::get(passive)->properties->defaults);
        reconciler.reconcile(passive, *label);
        CHECK_FALSE(label->hitTestVisible());
        CHECK_FALSE(label->isFocusable());
        CHECK(label->decorations().empty());
    }
    SECTION("Editors can override both constructor defaults without losing edited text") {
        jewel::TextBox builder("draft");
        builder.cursor(jewel::CursorShape::Default);
        builder.focusOnPress(false);
        const Element custom = std::move(builder) | p::Placeholder << "Write";
        auto root = mount(custom, dispatcher);
        auto* field = dynamic_cast<jewel::TextBox*>(root.get());
        REQUIRE(field);
        CHECK(field->cursor() == jewel::CursorShape::Default);
        CHECK_FALSE(field->isFocusOnPress());
        field->text("edited");
        const Element standard = jewel::TextBox("draft") | p::AcceptsReturn << true;
        REQUIRE(ElementAccess::get(standard)->properties->defaults);
        reconciler.reconcile(standard, *field);
        CHECK(field->cursor() == jewel::CursorShape::IBeam);
        CHECK(field->isFocusOnPress());
        CHECK(field->text() == "edited");
        CHECK(field->placeholder().empty());
        CHECK(field->acceptsReturn());
        reconciler.reconcile(custom, *field);
        CHECK(field->cursor() == jewel::CursorShape::Default);
        CHECK_FALSE(field->isFocusOnPress());
    }
}

TEST_CASE("Sparse selection pipes retain callbacks, inherited values and bindings", "[property]") {
    using jewel::detail::ElementAccess;
    Dispatcher dispatcher;
    Reconciler reconciler;
    SECTION("Three-state check box") {
        using State = jewel::CheckBox::CheckState;
        State observed = State::Unchecked;
        jewel::CheckBox builder("Select all");
        builder.checkState(State::Checked).onToggled([&](State state) { observed = state; });
        const Element declaration = std::move(builder) | p::IsThreeState << true;
        REQUIRE(ElementAccess::get(declaration)->properties->defaults);
        auto root = mount(declaration, dispatcher);
        auto* check = dynamic_cast<jewel::CheckBox*>(root.get());
        REQUIRE(check);
        check->toggle();
        CHECK(observed == State::Indeterminate);
        reconciler.reconcile(jewel::CheckBox("Select all") | p::IsThreeState << false, *check);
        check->toggle();
        CHECK(check->isChecked());
        CHECK(observed == State::Indeterminate);
    }
    SECTION("Toggle button collects inherited button state and its own selection") {
        Property<bool> selected{false};
        int clicks = 0;
        jewel::ToggleButton builder("Pin");
        builder.variant("outlined").onClick([&](const auto&) { ++clicks; });
        const Element declaration = std::move(builder) | p::IsChecked << jewel::bindTwoWay(selected);
        REQUIRE(ElementAccess::get(declaration)->properties->defaults);
        auto root = mount(declaration, dispatcher);
        auto* toggle = dynamic_cast<jewel::ToggleButton*>(root.get());
        REQUIRE(toggle);
        CHECK(toggle->text() == "Pin");
        CHECK(toggle->variant() == "outlined");
        toggle->performClick();
        CHECK(selected.get());
        CHECK(clicks == 1);
        reconciler.reconcile(jewel::ToggleButton("Other") | p::IsChecked << false, *toggle);
        CHECK_FALSE(toggle->checked());
        CHECK(toggle->variant().empty());
        toggle->performClick();
        CHECK(clicks == 1);
        selected.set(false);
        CHECK(toggle->checked());
    }
}

TEST_CASE("A base rvalue pipe keeps properties collected by the actual derived control", "[property]") {
    struct Derived : jewel::Button {
        void collectProperties(std::vector<jewel::PropertyEntry>& entries) const override {
            Button::collectProperties(entries);
            jewel::addProperty(entries, jewel::Grid::RowProperty, 7);
        }
    };
    Dispatcher dispatcher;
    Derived builder;
    jewel::Button& base = builder;
    const Element element = std::move(base) | p::Text << "derived";
    auto root = mount(element, dispatcher);
    REQUIRE(root);
    CHECK(root->getProperty(jewel::Button::TextProperty) == "derived");
    CHECK(jewel::Grid::row(*root) == 7);
}

TEST_CASE("Sparse declarations preserve edits and reset removed values across table formats", "[property]") {
    using jewel::Button;
    using jewel::detail::PropertyDefaults;
    namespace p = jewel::properties;
    Dispatcher dispatcher;
    Reconciler reconciler;
    const auto& base = PropertyDefaults::seed<Button>();
    Property<std::string> source{std::string("one")};
    const Element bound = base | jewel::as<Button> | p::Text << jewel::bind(source)
        | p::Opacity << 0.25f | jewel::Grid::Row << 2;
    auto root = mount(Button("old"), dispatcher);
    auto* button = dynamic_cast<Button*>(root.get());
    REQUIRE(button);
    reconciler.reconcile(bound, *button);
    REQUIRE(button->text() == "one");
    REQUIRE(jewel::Grid::row(*button) == 2);
    for (int i = 0; i < 3; ++i) {
        button->text("edit");
        reconciler.reconcile(bound, *button);
        CHECK(button->text() == "one");
    }
    source.set("two");
    CHECK(button->text() == "two");
    reconciler.reconcile(base, *button);
    CHECK(button->opacity() == 1.0f);
    CHECK_FALSE(button->hasAttached(jewel::Grid::RowProperty));
    source.set("stale");
    CHECK(button->text().empty());
    button->text("local");
    reconciler.reconcile(Button(), *button);
    CHECK(button->text() == "local");
    reconciler.reconcile(bound, *button);
    reconciler.reconcile(Button(), *button);
    CHECK(button->text().empty());
    CHECK(button->opacity() == 1.0f);
}

TEST_CASE("Mounted widgets share only immutable property tables until redeclared", "[property]") {
    using jewel::detail::ElementAccess;
    using jewel::detail::WidgetAccess;
    Dispatcher dispatcher;
    Reconciler reconciler;
    Element original = jewel::Button("Save");
    const jewel::Element changed = original | jewel::properties::Opacity << 0.5f;
    auto mounted = mount(original, dispatcher);
    REQUIRE(mounted);
    CHECK(mounted->opacity() == 1.0f);
    const std::weak_ptr table = ElementAccess::get(original)->properties;
    CHECK(table.lock() == ElementAccess::get(original | jewel::properties::Key << "other")->properties);
    original = {};
    REQUIRE_FALSE(table.expired());
    CHECK(table.lock() == WidgetAccess::declaredProperties(*mounted));
    reconciler.reconcile(changed, *mounted);
    CHECK(table.expired());
    CHECK(mounted->opacity() == 0.5f);
}

TEST_CASE("Replacing one snapshot entry keeps sibling values alive after the prototype dies",
          "[property]") {
    Dispatcher dispatcher;
    Property<std::string> source{std::string("Bound")};
    const Element declaration = [&] {
        jewel::Button prototype("Original");
        prototype.variant("outlined").name("Long accessible button name").blur(4.0f);
        return std::move(prototype)
            | jewel::properties::Opacity << 0.5f
            | jewel::properties::TabIndex << 7
            | jewel::properties::Text << jewel::bind(source);
    }();
    const auto mounted = mount(declaration, dispatcher);
    auto* button = dynamic_cast<jewel::Button*>(mounted.get());
    REQUIRE(button != nullptr);
    CHECK(button->blur() == 4.0f);
    CHECK(button->opacity() == 0.5f);
    CHECK(button->name() == "Long accessible button name");
    CHECK(button->tabIndex() == 7);
    CHECK(button->variant() == "outlined");
    CHECK(button->text() == "Bound");
    source.set("Changed");
    CHECK(button->text() == "Changed");
}

TEST_CASE("Replacing popup references releases them independently of the snapshot", "[property]") {
    Dispatcher dispatcher;
    jewel::WeakRef<Widget> weak;
    Element declaration = [&] {
        Ref<Widget> popup(new Border(dispatcher));
        weak = jewel::WeakRef<Widget>(popup);
        jewel::Button prototype("Open");
        prototype.flyout(popup).contextMenu(popup);
        return Element(prototype) | jewel::properties::Flyout << Ref<Widget>{};
    }();
    REQUIRE_FALSE(weak.expired());
    declaration = declaration | jewel::properties::ContextMenu << Ref<Widget>{};
    CHECK(weak.expired());
    const auto mounted = mount(declaration, dispatcher);
    CHECK_FALSE(mounted->flyout());
    CHECK_FALSE(mounted->contextMenu());
}

TEST_CASE("TextBox declarations restore multiline settings without resetting edits", "[property]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const Element multiline = jewel::TextBox("initial").wrapping(jewel::TextWrapping::Wrap)
                                  .acceptsReturn(true);
    auto mounted = reconciler.mount(multiline, dispatcher);
    auto* box = dynamic_cast<jewel::TextBox*>(mounted.get());
    REQUIRE(box != nullptr);
    CHECK(box->wrapping() == jewel::TextWrapping::Wrap);
    CHECK(box->acceptsReturn());
    box->text("edited");
    const auto paint = box->paintVersion();
    reconciler.reconcile(Element(jewel::TextBox("initial")), *box);
    CHECK(box->wrapping() == jewel::TextWrapping::NoWrap);
    CHECK_FALSE(box->acceptsReturn());
    CHECK(box->text() == "edited");
    CHECK(box->paintVersion() > paint);
}

TEST_CASE("ListItem declarations preserve and reset the variant", "[property]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    auto mounted = reconciler.mount(Element(jewel::ListItem("Home").variant("navigation")),
                                    dispatcher);
    auto* item = dynamic_cast<jewel::ListItem*>(mounted.get());
    REQUIRE(item != nullptr);
    CHECK(item->variant() == "navigation");
    reconciler.reconcile(Element(jewel::ListItem("Home")), *item);
    CHECK(item->variant().empty());
}

TEST_CASE("An element property value goes through the key", "[property]") {
    const CornerRadii corners = CornerRadii::uniform(6.0f);
    const std::optional<CornerRadii> overridden = corners;
    const Element element =
        Border() | jewel::properties::CornerRadii << overridden;

    Dispatcher dispatcher;
    Ref<Widget> mounted = mount(element, dispatcher);
    auto* border = dynamic_cast<Border*>(mounted.get());
    REQUIRE(border != nullptr);
    CHECK(border->cornerRadius() == corners);
    // 通过键读取到的值与访问器报告的值相同。
    CHECK(mounted->getProperty(jewel::Control::CornerRadiiProperty) == overridden);
}

TEST_CASE("Measured fields invalidate once for bindings and setters", "[property]") {
    Dispatcher dispatcher;
    Property<std::string> source{std::string("Save")};
    const jewel::Element element = jewel::Button() | jewel::properties::Text << jewel::bind(source);
    Ref<Widget> mounted = mount(element, dispatcher);
    auto* button = dynamic_cast<jewel::Button*>(mounted.get());
    REQUIRE(button != nullptr);
    REQUIRE(button->text() == "Save");
    int notifications = 0;
    const auto subscription = button->observeProperty(
        jewel::Button::TextProperty, [&](const std::string&) { ++notifications; });
    const auto property = button->propertyVersion();
    const auto measure = button->measureVersion();
    const auto paint = button->paintVersion();
    source.set("Send");
    CHECK(button->text() == "Send");
    button->text("Send");
    CHECK(notifications == 1);
    CHECK(button->propertyVersion() == property + 1);
    CHECK(button->measureVersion() == measure + 1);
    CHECK(button->paintVersion() == paint + 1);
    button->text("Done");
    CHECK(notifications == 2);
    CHECK(button->propertyVersion() == property + 2);
}

TEST_CASE("Detached builders reject live bindings before changing either endpoint", "[property]") {
    Dispatcher dispatcher;
    Property<std::string> source{"original"};
    const auto binding = jewel::bindTwoWay(source);
    Ref<Border> builder(new Border());
    REQUIRE_FALSE(builder->isAttached());
    REQUIRE_THROWS_AS(builder->bindProperty(jewel::TooltipService::TextProperty, binding),
                      jewel::LogicError);
    CHECK_FALSE(builder->hasAttached(jewel::TooltipService::TextProperty));
    builder->setProperty(jewel::TooltipService::TextProperty, std::string("local"));
    CHECK(source.get() == "original");
    source.set("updated");
    CHECK(builder->getProperty(jewel::TooltipService::TextProperty) == "local");

    const Element declaration = *builder;
    auto mounted = mount(declaration | jewel::TooltipService::Text << binding, dispatcher);
    CHECK(mounted->getProperty(jewel::TooltipService::TextProperty) == "updated");
    mounted->setProperty(jewel::TooltipService::TextProperty, std::string("edited"));
    CHECK(source.get() == "edited");
}

TEST_CASE("A dispatcher-owned instance can bind before entering a tree", "[property]") {
    Dispatcher dispatcher;
    Property<float> opacity{0.5f};
    Ref<Widget> widget(new Widget(dispatcher));
    widget->bindProperty(Widget::OpacityProperty, jewel::bind(opacity));
    CHECK(widget->opacity() == 0.5f);
    opacity.set(0.25f);
    CHECK(widget->opacity() == 0.25f);
}

TEST_CASE("A binding pushes its value and follows the source", "[property]") {
    Property<Brush> source{colour(0xFF00FF00)};
    const Element element =
        Border() | jewel::properties::Background << jewel::bind(source);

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

TEST_CASE("Shared tables replay bindings and non-comparable shapes at the mask boundary", "[property]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Property<float> source{0.25f};
    const Element plain = Border();
    std::vector<jewel::PropertyEntry> properties;
    const int count = GENERATE(64, 65);
    std::vector<std::unique_ptr<jewel::PropertyDescriptor<int>>> keys;
    for (int i = 0; i < count - 2; ++i) {
        keys.push_back(std::make_unique<jewel::PropertyDescriptor<int>>(
            "Border.PaddingEntry", [](Widget&, const int&) { return false; },
            [](const Widget&) { return 0; }, &jewel::detail::bindPropertyThrough<int>,
            jewel::Invalidation::None));
        jewel::addProperty(properties, *keys.back(), i);
    }
    jewel::addProperty(properties, Widget::ClipProperty, rectShape(Rect{0, 0, 10, 10}));
    const auto bound = jewel::detail::ElementAccess::make(
        plain.type(), {}, 0, {}, nullptr, std::move(properties),
        jewel::detail::ElementAccess::factory(plain)) | jewel::properties::Opacity << jewel::bind(source);
    REQUIRE(jewel::detail::ElementAccess::properties(bound).size() == static_cast<std::size_t>(count));
    auto widget = reconciler.mount(bound, dispatcher);
    REQUIRE(widget);
    reconciler.reconcile(bound, *widget);
    widget->clip({});
    widget->opacity(0.75f);
    reconciler.reconcile(bound, *widget);
    CHECK_FALSE(widget->clip().isEmpty());
    CHECK(widget->opacity() == 0.25f);
    source.set(0.5f);
    CHECK(widget->opacity() == 0.5f);
    reconciler.reconcile(plain, *widget);
    source.set(0.125f);
    CHECK(widget->opacity() == 1.0f);
    CHECK(widget->clip().isEmpty());
}

TEST_CASE("Shadowed two-way bindings never subscribe or write back", "[property]") {
    using jewel::detail::ElementAccess;
    Dispatcher dispatcher;
    Reconciler reconciler;
    Property<float> source{0.25f};
    const Element plain = Border();
    const jewel::Element bound = ElementAccess::make(plain.type(), {}, 0, {}, nullptr)
                           | jewel::properties::Opacity << jewel::bindTwoWay(source);
    const auto binding = ElementAccess::properties(bound).front();
    const auto make = [&](std::vector<jewel::PropertyEntry> entries) {
        return ElementAccess::make(plain.type(), {}, 0, {}, nullptr, std::move(entries),
                                   ElementAccess::factory(plain));
    };
    std::vector<jewel::PropertyEntry> entries{binding};
    jewel::addProperty(entries, Widget::OpacityProperty, 0.75f);
    const auto fixed = make(entries);
    auto widget = mount(fixed, dispatcher);
    CHECK(source.get() == 0.25f);
    source.set(0.5f);
    CHECK(widget->opacity() == 0.75f);
    entries.push_back(binding);
    const auto live = make(entries);
    reconciler.reconcile(live, *widget);
    CHECK(widget->opacity() == 0.5f);
    widget->opacity(0.125f);
    CHECK(source.get() == 0.125f);
    reconciler.reconcile(fixed, *widget);
    CHECK(widget->opacity() == 0.75f);
    CHECK(source.get() == 0.125f);
    source.set(0.25f);
    CHECK(widget->opacity() == 0.75f);
    jewel::Element rebound = fixed | jewel::properties::Opacity << jewel::bindTwoWay(source);
    reconciler.reconcile(rebound, *widget);
    CHECK(widget->opacity() == 0.25f);
}

TEST_CASE("Rebinding a key replaces the subscription instead of stacking it", "[property]") {
    Property<Brush> first{colour(0xFF0000FF)};
    Property<Brush> second{colour(0xFF00FFFF)};

    Dispatcher dispatcher;
    auto border = Ref<Border>(new Border(dispatcher));
    Ref<Widget> widget(border.get());
    widget->addRef();
    border->setProperty(Border::BackgroundProperty, colour(0xFF0000FF));
    Reconciler reconciler;

    // 对同一控件用不同数据源做两次协调：第二个绑定必须替换第一个，
    // 而不是叠加。
    Element bound = Border() | jewel::properties::Background << jewel::bind(first);
    reconciler.reconcile(bound, *widget);
    bound = Border() | jewel::properties::Background << jewel::bind(second);
    reconciler.reconcile(bound, *widget);

    first.set(colour(0xFF112233));
    REQUIRE(border->background().asSolid() != nullptr);
    CHECK(border->background().asSolid()->color != jewel::Color::fromArgb(0xFF112233));

    second.set(colour(0xFF445566));
    REQUIRE(border->background().asSolid() != nullptr);
    CHECK(border->background().asSolid()->color == jewel::Color::fromArgb(0xFF445566));
}

TEST_CASE("Replacing a two-way declaration disconnects both directions before writing", "[property]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Property<float> first{0.25f};
    Property<float> second{0.75f};
    const Element plain = Border();
    const jewel::Element bound = plain | jewel::properties::Opacity << jewel::bindTwoWay(first);
    auto widget = reconciler.mount(bound, dispatcher);
    REQUIRE(widget);
    REQUIRE(widget->opacity() == 0.25f);
    SECTION("another source") {
        reconciler.reconcile(plain | jewel::properties::Opacity << jewel::bindTwoWay(second), *widget);
        CHECK(widget->opacity() == 0.75f);
        CHECK(first.get() == 0.25f);
        widget->opacity(0.5f);
        CHECK(second.get() == 0.5f);
    }
    SECTION("a literal value") {
        reconciler.reconcile(plain, *widget);
        CHECK(widget->opacity() == 1.0f);
        CHECK(first.get() == 0.25f);
        widget->opacity(0.5f);
    }
    SECTION("the key disappears") {
        const auto sparse = jewel::detail::ElementAccess::make(plain.type(), {}, 0, {}, nullptr);
        reconciler.reconcile(sparse, *widget);
        widget->opacity(0.5f);
    }
    SECTION("an instance binding took over before the key disappeared") {
        widget->bindProperty(Widget::OpacityProperty, jewel::bindTwoWay(second));
        reconciler.reconcile(jewel::detail::ElementAccess::make(plain.type(), {}, 0, {}, nullptr), *widget);
        widget->opacity(0.5f);
        CHECK(second.get() == 0.5f);
    }
    CHECK(first.get() == 0.25f);
    first.set(0.125f);
    CHECK(widget->opacity() == 0.5f);
}

TEST_CASE("Reusing a binding refreshes its value without resubscribing or writing back", "[property]") {
    struct Source final : jewel::detail::BindingSource<float> {
        mutable int subscriptions = 0;
        mutable int writes = 0;
        float value = 0.25f;
        bool connected() const noexcept override { return true; }
        bool writable() const noexcept override { return true; }
        float snapshot(const std::optional<float>&) const override { return value; }
        jewel::Subscription subscribe(std::function<void(const float&)>) const override {
            ++subscriptions;
            return {};
        }
        void write(const float&) const override { ++writes; }
    };
    Dispatcher dispatcher;
    Reconciler reconciler;
    auto source = std::make_shared<Source>();
    const auto binding = jewel::detail::BindingAccess::make<float>(source, jewel::BindingMode::TwoWay);
    const jewel::Element bound = Border() | jewel::properties::Opacity << binding;
    auto widget = reconciler.mount(bound, dispatcher);
    REQUIRE(widget);
    REQUIRE(source->subscriptions == 1);
    source->value = 0.75f;
    reconciler.reconcile(bound, *widget);
    CHECK(widget->opacity() == 0.75f);
    source->value = 0.5f;
    reconciler.reconcile(bound | jewel::properties::ZIndex << 3, *widget);
    CHECK(widget->opacity() == 0.5f);
    CHECK(source->subscriptions == 1);
    CHECK(source->writes == 0);
    widget->opacity(0.125f);
    CHECK(source->writes == 1);
    jewel::detail::WidgetAccess::setLoaded(*widget, false);
    reconciler.reconcile(bound, *widget);
    CHECK(source->subscriptions == 2);
}

TEST_CASE("A binding refresh supersedes queued values without losing later updates", "[property]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Property<float> source{0.25f};
    const jewel::Element bound = Border() | jewel::properties::Opacity << jewel::bindTwoWay(source);
    auto widget = reconciler.mount(bound, dispatcher);
    REQUIRE(widget);
    std::thread worker([&] { source.set(0.5f); });
    worker.join();
    source.set(0.75f);
    reconciler.reconcile(bound, *widget);
    REQUIRE(dispatcher.runPending() > 0);
    CHECK(widget->opacity() == 0.75f);
    CHECK(source.get() == 0.75f);
    std::thread later([&] { source.set(0.125f); });
    later.join();
    REQUIRE(dispatcher.runPending() > 0);
    CHECK(widget->opacity() == 0.125f);
}

TEST_CASE("A synchronous subscription cannot publish after reentrant replacement", "[property]") {
    struct Source final : jewel::detail::BindingSource<float> {
        std::function<void()> replace;
        bool connected() const noexcept override { return true; }
        bool writable() const noexcept override { return false; }
        float snapshot(const std::optional<float>&) const override { return 0.25f; }
        jewel::Subscription subscribe(std::function<void(const float&)> handler) const override {
            replace();
            handler(0.5f);
            return {};
        }
        void write(const float&) const override {}
    };
    Dispatcher dispatcher;
    Property<float> replacement{0.75f};
    auto widget = mount(Element(Border()), dispatcher);
    auto source = std::make_shared<Source>();
    source->replace = [&] {
        widget->bindProperty(Widget::OpacityProperty, jewel::bindTwoWay(replacement));
    };
    widget->bindProperty(Widget::OpacityProperty,
                         jewel::detail::BindingAccess::make<float>(source, jewel::BindingMode::OneWay));
    CHECK(widget->opacity() == 0.75f);
    CHECK(replacement.get() == 0.75f);
    replacement.set(0.125f);
    CHECK(widget->opacity() == 0.125f);
}

TEST_CASE("Queued updates cannot cross an instance binding replacement", "[property]") {
    Dispatcher dispatcher;
    Property<float> first{0.25f};
    Property<float> second{0.75f};
    auto widget = mount(Element(Border()), dispatcher);
    widget->bindProperty(Widget::OpacityProperty, jewel::bind(first));
    std::thread worker([&] { first.set(0.5f); });
    worker.join();
    widget->bindProperty(Widget::OpacityProperty, jewel::bindTwoWay(second));
    REQUIRE(dispatcher.runPending() > 0);
    CHECK(widget->opacity() == 0.75f);
    CHECK(second.get() == 0.75f);
}

TEST_CASE("Leaving the tree drops the binding", "[property]") {
    Property<Brush> source{colour(0xFF010203)};

    Dispatcher dispatcher;
    auto column = Ref<Column>(new Column(dispatcher));
    Ref<Widget> root(column.get());
    root->addRef();
    Reconciler reconciler;
    column->setChildren({});

    const Element child = Border() | jewel::properties::Background << jewel::bind(source);
    reconciler.reconcile(Column().children({child}), *root);
    REQUIRE(column->children().size() == 1);

    // 卸载会清除订阅：之后的写入不能触达已销毁的控件。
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
    std::optional<CornerRadii> last;
    const jewel::Subscription subscription =
        widget->observeProperty(jewel::Control::CornerRadiiProperty,
                                [&](const std::optional<CornerRadii>& value) {
                                    ++notifications;
                                    last = value;
                                });

    // 链式设置器同样通过这个键写入。
    border->cornerRadius(4.0f);
    CHECK(notifications == 1);
    CHECK(last == std::optional<CornerRadii>(CornerRadii::uniform(4.0f)));

    // 再次写入相同的值不产生变化，必须保持静默。
    border->cornerRadius(4.0f);
    CHECK(notifications == 1);

    // 声明式的值也同样通过这个键写入。
    widget->setProperty(jewel::Control::CornerRadiiProperty,
                        std::optional<CornerRadii>(CornerRadii::uniform(9.0f)));
    CHECK(notifications == 2);
    CHECK(last == std::optional<CornerRadii>(CornerRadii::uniform(9.0f)));
}

TEST_CASE("A TwoWay binding writes control changes back to the source", "[property]") {
    Property<std::optional<CornerRadii>> source{std::optional<CornerRadii>(CornerRadii::uniform(2.0f))};

    Dispatcher dispatcher;
    auto border = Ref<Border>(new Border(dispatcher));
    Ref<Widget> widget(border.get());
    widget->addRef();

    Reconciler reconciler;
    reconciler.reconcile(Border() | jewel::properties::CornerRadii << jewel::bindTwoWay(source),
                         *widget);

    // 挂载时：数据源 -> 控件。
    CHECK(border->cornerRadius() == CornerRadii::uniform(2.0f));

    // 控件 -> 数据源：可写绑定安装的第二个订阅。
    border->cornerRadius(10.0f);
    CHECK(source.get() == std::optional<CornerRadii>(CornerRadii::uniform(10.0f)));
}

TEST_CASE("Control data properties are keys, so elements carry them", "[property]") {
    const Element tree = Column().children({
        jewel::Button("Save"),
        jewel::TextBox().text("typed"),
        jewel::ToggleSwitch().checked(true),
        jewel::CheckBox("同意").checkState(jewel::CheckBox::CheckState::Indeterminate),
        jewel::RadioButton("单选").groupName("size"),
        jewel::ProgressBar().value(30.0f).isIndeterminate(true),
        jewel::Slider().value(35.0f).step(5.0f),
        jewel::ProgressRing().value(60.0f),
    });

    Dispatcher dispatcher;
    Ref<Widget> mounted = mount(tree, dispatcher);
    auto* column = dynamic_cast<Column*>(mounted.get());
    REQUIRE(column != nullptr);
    REQUIRE(column->children().size() == 8);

    auto* button = dynamic_cast<jewel::Button*>(column->children()[0].get());
    auto* box = dynamic_cast<jewel::TextBox*>(column->children()[1].get());
    auto* toggle = dynamic_cast<jewel::ToggleSwitch*>(column->children()[2].get());
    auto* check = dynamic_cast<jewel::CheckBox*>(column->children()[3].get());
    auto* radio = dynamic_cast<jewel::RadioButton*>(column->children()[4].get());
    auto* progress = dynamic_cast<jewel::ProgressBar*>(column->children()[5].get());
    auto* slider = dynamic_cast<jewel::Slider*>(column->children()[6].get());
    auto* ring = dynamic_cast<jewel::ProgressRing*>(column->children()[7].get());
    REQUIRE(button != nullptr);
    REQUIRE(box != nullptr);
    REQUIRE(toggle != nullptr);
    REQUIRE(check != nullptr);
    REQUIRE(radio != nullptr);
    REQUIRE(progress != nullptr);
    REQUIRE(slider != nullptr);
    REQUIRE(ring != nullptr);
    CHECK(button->text() == "Save");
    CHECK(box->text() == "typed");
    CHECK(toggle->isChecked());
    CHECK(check->text() == "同意");
    CHECK(check->checkState() == jewel::CheckBox::CheckState::Indeterminate);
    CHECK_FALSE(check->isThreeState());
    CHECK(radio->text() == "单选");
    CHECK(radio->groupName() == "size");
    CHECK_FALSE(radio->isChecked());
    CHECK(progress->value() == 30.0f);
    CHECK(progress->isIndeterminate());
    CHECK(slider->value() == 35.0f);
    CHECK(slider->step() == 5.0f);
    CHECK(ring->value() == 60.0f);
    CHECK_FALSE(ring->isIndeterminate());
    // 通过各键读取得到相同的值。
    CHECK(column->children()[0]->getProperty(jewel::Button::TextProperty) == "Save");
    CHECK(column->children()[1]->getProperty(jewel::TextBox::TextProperty) == "typed");
    CHECK(column->children()[2]->getProperty(jewel::ToggleSwitch::CheckedProperty));
    CHECK(column->children()[3]->getProperty(jewel::CheckBox::TextProperty) == "同意");
    CHECK(column->children()[3]->getProperty(jewel::CheckBox::CheckStateProperty) ==
          jewel::CheckBox::CheckState::Indeterminate);
    CHECK(column->children()[4]->getProperty(jewel::RadioButton::TextProperty) == "单选");
    CHECK(column->children()[4]->getProperty(jewel::RadioButton::GroupNameProperty) == "size");
    CHECK_FALSE(column->children()[4]->getProperty(jewel::RadioButton::IsCheckedProperty));
    CHECK(column->children()[5]->getProperty(jewel::ProgressBar::ValueProperty) == 30.0f);
    CHECK(column->children()[5]->getProperty(jewel::ProgressBar::MinimumProperty) == 0.0f);
    CHECK(column->children()[5]->getProperty(jewel::ProgressBar::MaximumProperty) == 100.0f);
    CHECK(column->children()[5]->getProperty(jewel::ProgressBar::IsIndeterminateProperty));
    CHECK(column->children()[6]->getProperty(jewel::Slider::ValueProperty) == 35.0f);
    CHECK(column->children()[6]->getProperty(jewel::Slider::StepProperty) == 5.0f);
    CHECK(column->children()[6]->getProperty(jewel::Slider::LargeStepProperty) == 10.0f);
    CHECK(column->children()[6]->getProperty(jewel::Slider::MinimumProperty) == 0.0f);
    CHECK(column->children()[6]->getProperty(jewel::Slider::MaximumProperty) == 100.0f);
    CHECK(column->children()[7]->getProperty(jewel::ProgressRing::ValueProperty) == 60.0f);
    CHECK(column->children()[7]->getProperty(jewel::ProgressRing::MinimumProperty) == 0.0f);
    CHECK(column->children()[7]->getProperty(jewel::ProgressRing::MaximumProperty) == 100.0f);
    CHECK_FALSE(column->children()[7]->getProperty(jewel::ProgressRing::IsIndeterminateProperty));
}

TEST_CASE("Every widget visual property is a key an element can carry", "[property]") {
    // 控件的视觉部分过去放在 `VisualPayload` 中；现在它是一张键表，
    // 因此声明式写法可以按身份访问其中任意一项。
    const Element element = Border()
                                | jewel::properties::Margin << jewel::Thickness{1, 2, 3, 4}
                                | jewel::properties::Opacity << 0.5f
                                | jewel::properties::ZIndex << 7;

    Dispatcher dispatcher;
    Ref<Widget> mounted = mount(element, dispatcher);
    CHECK(mounted->margin() == jewel::Thickness{1, 2, 3, 4});
    CHECK(mounted->opacity() == Catch::Approx(0.5f));
    CHECK(mounted->zIndex() == 7);
    CHECK(mounted->getProperty(Widget::OpacityProperty) == Catch::Approx(0.5f));
}

TEST_CASE("Control state properties are keys, so an element can disable a control", "[property]") {
    // 控件、控制类与具体控制类的键表必须串成一条链：混合使用三者的声明
    // 必须能触达全部三张表。
    const Element element = jewel::Button("Save")
                                | jewel::properties::Margin << jewel::Thickness{5, 0, 0, 0}
                                | jewel::properties::Enabled << false
                                | jewel::properties::TabIndex << 3;

    Dispatcher dispatcher;
    Ref<Widget> mounted = mount(element, dispatcher);
    auto* button = dynamic_cast<jewel::Button*>(mounted.get());
    REQUIRE(button != nullptr);
    CHECK_FALSE(button->isEnabled());
    CHECK(button->tabIndex() == 3);
    CHECK(button->margin() == jewel::Thickness{5, 0, 0, 0});
}

TEST_CASE("A text block carries its typography through the keys", "[property]") {
    const Element element =
        jewel::TextBlock("label")
            | jewel::properties::Text << "other"
            | jewel::properties::Alignment << jewel::TextAlignment::Center
            | jewel::properties::MaxLines << 2u;

    Dispatcher dispatcher;
    Ref<Widget> mounted = mount(element, dispatcher);
    auto* block = dynamic_cast<jewel::TextBlock*>(mounted.get());
    REQUIRE(block != nullptr);
    CHECK(block->text() == "other");
    CHECK(block->alignment() == jewel::TextAlignment::Center);
    CHECK(block->maxLines() == 2u);
}

TEST_CASE("A clamped widget property does not report a change it discards", "[property]") {
    // 设置器先做钳制再按键比较：否则越界写入会宣告一次变化，
    // 而写入方随后又把它丢掉。
    Dispatcher dispatcher;
    auto border = Ref<Border>(new Border(dispatcher));
    Ref<Widget> widget(border.get());
    widget->addRef();

    int notifications = 0;
    const jewel::Subscription subscription =
        widget->observeProperty(Widget::OpacityProperty, [&](float) { ++notifications; });

    border->opacity(2.0f);
    CHECK(notifications == 0);
    CHECK(widget->getProperty(Widget::OpacityProperty) == Catch::Approx(1.0f));

    border->opacity(0.25f);
    CHECK(notifications == 1);
    CHECK(widget->getProperty(Widget::OpacityProperty) == Catch::Approx(0.25f));
}

TEST_CASE("Container inputs are keys, so an element carries them", "[property]") {
    // 容器负载已经移除：间距、轨道与滚动条设置都是普通属性，
    // 声明式写法用同样的方式触达它们。
    Dispatcher dispatcher;
    Ref<Widget> columnWidget = mount(Column().spacing(6.0f), dispatcher);
    Ref<Widget> wrapWidget =
        mount(jewel::Wrap().spacing(2.0f).lineSpacing(3.0f), dispatcher);
    Ref<Widget> gridWidget = mount(
        jewel::Grid().columns({jewel::GridLength::pixels(10.0f)}).columnSpacing(4.0f), dispatcher);
    Ref<Widget> viewerWidget = mount(jewel::ScrollViewer().scrollBarThickness(10.0f).verticalScrollBarVisibility(
                                         jewel::ScrollBarVisibility::Hidden),
                                     dispatcher);

    auto* column = dynamic_cast<Column*>(columnWidget.get());
    auto* wrap = dynamic_cast<jewel::Wrap*>(wrapWidget.get());
    auto* grid = dynamic_cast<jewel::Grid*>(gridWidget.get());
    auto* viewer = dynamic_cast<jewel::ScrollViewer*>(viewerWidget.get());
    REQUIRE(column != nullptr);
    REQUIRE(wrap != nullptr);
    REQUIRE(grid != nullptr);
    REQUIRE(viewer != nullptr);
    CHECK(column->spacing() == Catch::Approx(6.0f));
    CHECK(wrap->lineSpacing() == Catch::Approx(3.0f));
    REQUIRE(grid->columns().size() == 1);
    CHECK(grid->columns()[0] == jewel::GridLength::pixels(10.0f));
    CHECK(grid->columnSpacing() == Catch::Approx(4.0f));
    CHECK(viewer->scrollBarThickness() == Catch::Approx(10.0f));
    CHECK(viewer->verticalScrollBarVisibility() == jewel::ScrollBarVisibility::Hidden);
}
