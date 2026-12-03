// Control layout smoke checks (design 05 §7, milestone S4.3/S4.7): the declarative
// tree an application builds has to measure, arrange and bind without any imperative
// wiring.

#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/ui/component.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/controls/toggle_switch.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>

#include "ui/reconciler.hpp"

using jewel::Border;
using jewel::Button;
using jewel::Column;
using jewel::CornerRadii;
using jewel::Dispatcher;
using jewel::Element;
using jewel::Ref;
using jewel::Row;
using jewel::TextBlock;
using jewel::TextBox;
using jewel::Thickness;
using jewel::ToggleSwitch;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

Element text(std::string value) {
    return Element(TextBlock(std::move(value)));
}

/// Stand-in for an application page: a component that only knows how to describe itself.
class PageComponent final : public jewel::Component {
public:
    explicit PageComponent(Dispatcher& dispatcher) : Component(dispatcher) {}

    jewel::TypeId typeId() const noexcept override { return typeIdOf<PageComponent>(); }

protected:
    Element build() override {
        return Column().spacing(8.0f).children({Element(Button("Go")), text("body")});
    }
};

Element gallery() {
    return Column()
        .spacing(16.0f)
        .padding(Thickness::all(24.0f))
        .children({
            text("JewelUI controls"),
            Row().spacing(12.0f).children({Element(Button("Save")), Element(Button("Disabled"))}),
            Element(TextBox()).withProperty(TextBox::PlaceholderKey, std::string("type here")),
            Element(ToggleSwitch()),
            Border()
                .cornerRadius(CornerRadii{4.0f, 12.0f, 24.0f, 12.0f})
                .children({text("rounded")}),
        });
}

} // namespace

TEST_CASE("A declarative control tree measures and arranges every child", "[controls]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(gallery(), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{640.0f, 480.0f});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, 640.0f, 480.0f});

    const auto children = root->children();
    REQUIRE(children.size() == 5);
    for (std::size_t index = 0; index < children.size(); ++index) {
        INFO("child " << index);
        CHECK(children[index]->layoutBounds().width > 0.0f);
        CHECK(children[index]->layoutBounds().height > 0.0f);
    }
    // Children follow one another down the column, none overlapping.
    for (std::size_t index = 1; index < children.size(); ++index) {
        INFO("child " << index);
        CHECK(children[index]->layoutBounds().y >=
              children[index - 1]->layoutBounds().y +
                  children[index - 1]->layoutBounds().height);
    }
}

TEST_CASE("Two-way bindings feed a declarative text box and label", "[controls]") {
    jewel::Property<std::string> typed{std::string("hello")};
    const Element tree = Column().children(
        {Element(TextBox()).withBinding(TextBox::TextKey, jewel::bindTwoWay(typed)),
         Element(TextBlock()).withBinding(TextBlock::TextKey, jewel::bind(typed))});

    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(tree, dispatcher);
    REQUIRE(root);
    REQUIRE(root->children().size() == 2);
    auto* box = dynamic_cast<TextBox*>(root->children()[0].get());
    auto* label = dynamic_cast<TextBlock*>(root->children()[1].get());
    REQUIRE(box != nullptr);
    REQUIRE(label != nullptr);

    CHECK(box->text() == "hello");
    CHECK(label->text() == "hello");

    // Source -> controls.
    typed.set("world");
    CHECK(box->text() == "world");
    CHECK(label->text() == "world");
}

TEST_CASE("A declared command runs when the control is activated", "[controls]") {
    int clicks = 0;
    Element button = Element(Button("Go")).withCommand([&clicks] { ++clicks; });
    Element toggle = Element(ToggleSwitch()).withCommand([&clicks] { ++clicks; });

    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> mounted = reconciler.mount(Column().children({button, toggle}), dispatcher);
    REQUIRE(mounted);
    REQUIRE(mounted->children().size() == 2);
    auto* primary = dynamic_cast<Button*>(mounted->children()[0].get());
    auto* switchControl = dynamic_cast<ToggleSwitch*>(mounted->children()[1].get());
    REQUIRE(primary != nullptr);
    REQUIRE(switchControl != nullptr);

    primary->performClick();
    CHECK(clicks == 1);
    switchControl->toggle();
    CHECK(clicks == 2);
}

TEST_CASE("A component lays out the subtree it built", "[controls]") {
    Dispatcher dispatcher;
    Ref<PageComponent> page(new PageComponent(dispatcher));
    Reconciler reconciler;

    // Nothing else would ever ask a directly hosted component to build, so its first
    // pass has to be pending by default.
    CHECK(page->rebuildRequested());
    reconciler.mountHosted(*page);
    CHECK_FALSE(page->rebuildRequested());
    REQUIRE(page->children().size() == 1);

    // And it has to measure/arrange like a content control, otherwise the subtree
    // stays at zero size and nothing renders.
    jewel::detail::measureWidget(*page, jewel::Size{400.0f, 300.0f});
    jewel::detail::arrangeWidget(*page, jewel::Rect{0.0f, 0.0f, 400.0f, 300.0f});
    CHECK(page->desiredSize().width > 0.0f);
    CHECK(page->desiredSize().height > 0.0f);
    CHECK(page->children()[0]->layoutBounds().width > 0.0f);
    CHECK(page->children()[0]->layoutBounds().height > 0.0f);
}
