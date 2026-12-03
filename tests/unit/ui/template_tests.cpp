// Control templates (design 05 §7.3/§7.5): a control can be drawn by an Element tree
// that lives outside its code, template bindings keep parts in sync through the same
// observer path a declarative binding uses, and replacing a template detaches the old
// instance cleanly.

#include <jewel/core/binding.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/templates/template_registry.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>
#include <string>

#include "ui/reconciler.hpp"

using jewel::Border;
using jewel::Button;
using jewel::ControlTemplate;
using jewel::Dispatcher;
using jewel::Element;
using jewel::Ref;
using jewel::TextBlock;
using jewel::TextBox;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

/// A minimal button look: a border holding a label, both exposed as parts.
ControlTemplate labelTemplate() {
    // The builder's children() wins over the Element getter, so build the frame first
    // and name it afterwards.
    Element root = Border().children({Element(TextBlock()).withPart("PART_Label")});
    root = root.withPart("PART_Background");
    return ControlTemplate(root)
        .part<Border>("PART_Background")
        .part<TextBlock>("PART_Label")
        .bind(Button::TextKey, "PART_Label", TextBlock::TextKey);
}

Ref<Widget> mount(const Element& element, Dispatcher& dispatcher) {
    Reconciler reconciler;
    Ref<Widget> widget = reconciler.mount(element, dispatcher);
    REQUIRE(widget);
    return widget;
}

/// Registry mutations are process wide, so every test starts and ends with an empty one.
struct RegistryGuard {
    RegistryGuard() { jewel::defaultTemplateRegistry().clear(); }

    ~RegistryGuard() { jewel::defaultTemplateRegistry().clear(); }
};

} // namespace

TEST_CASE("A template instance mounts its tree and resolves parts", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    Ref<Widget> widget = mount(Element(Button("Go")), dispatcher);
    auto* button = dynamic_cast<Button*>(widget.get());
    REQUIRE(button != nullptr);
    REQUIRE_FALSE(button->hasTemplateInstance());

    button->templateOverride(labelTemplate());

    REQUIRE(button->hasTemplateInstance());
    // The template tree replaced whatever the control painted itself.
    REQUIRE(button->children().size() == 1);
    auto* background = button->part<Border>("PART_Background");
    auto* label = button->part<TextBlock>("PART_Label");
    REQUIRE(background != nullptr);
    REQUIRE(label != nullptr);
    // A part lookup with the wrong type reports null instead of a lie.
    CHECK(button->part<TextBox>("PART_Label") == nullptr);
    CHECK(button->part<TextBlock>("PART_Missing") == nullptr);
}

TEST_CASE("A template binding follows the control property without rebuilding", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    Ref<Widget> widget = mount(Element(Button("Go")), dispatcher);
    auto* button = dynamic_cast<Button*>(widget.get());
    REQUIRE(button != nullptr);
    button->templateOverride(labelTemplate());

    auto* label = button->part<TextBlock>("PART_Label");
    REQUIRE(label != nullptr);
    // The binding pushes the current value when the template is instantiated.
    CHECK(label->text() == "Go");

    button->text("Next");
    CHECK(label->text() == "Next");
    // Same widget: a template binding writes the target property, it does not rebuild.
    CHECK(button->part<TextBlock>("PART_Label") == label);
    REQUIRE(button->children().size() == 1);
}

TEST_CASE("Replacing a template detaches the old instance", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    Ref<Widget> widget = mount(Element(Button("Go")), dispatcher);
    auto* button = dynamic_cast<Button*>(widget.get());
    REQUIRE(button != nullptr);
    button->templateOverride(labelTemplate());
    auto* oldLabel = button->part<TextBlock>("PART_Label");
    REQUIRE(oldLabel != nullptr);

    Element replacement = Border().children({Element(TextBox()).withPart("PART_Input")});
    button->templateOverride(
        ControlTemplate(replacement).part<Border>("PART_Frame", false).part<TextBox>("PART_Input"));

    // The old tree is gone, so its parts no longer resolve ...
    CHECK(button->part<TextBlock>("PART_Label") == nullptr);
    // ... and the new one is live.
    auto* input = button->part<TextBox>("PART_Input");
    REQUIRE(input != nullptr);
    // The old binding was unsubscribed: writing the control property must not reach the
    // destroyed label (a stale subscription would be a use-after-free, not a wrong value).
    CHECK_NOTHROW(button->text("Later"));
    CHECK(input->text().empty());
}

TEST_CASE("Template priority is instance, then keyed registry, then the default", "[template]") {
    RegistryGuard guard;
    jewel::TemplateRegistry& registry = jewel::defaultTemplateRegistry();
    Dispatcher dispatcher;

    // A registry default only applies while no keyed entry and no instance exist.
    registry.add(Button::typeTag(), "", labelTemplate());
    Ref<Widget> fromDefault = mount(Element(Button("a")), dispatcher);
    auto* defaultButton = dynamic_cast<Button*>(fromDefault.get());
    REQUIRE(defaultButton != nullptr);
    CHECK(defaultButton->hasTemplateInstance());
    REQUIRE(defaultButton->part<TextBlock>("PART_Label") != nullptr);
    CHECK(defaultButton->part<TextBlock>("PART_Label")->text() == "a");

    // A keyed entry wins over the default for a control that selects it.
    registry.add(Button::typeTag(),
                 "plain",
                 ControlTemplate(Element(Border()).withPart("PART_Box")).part<Border>("PART_Box"));
    Ref<Widget> keyed = mount(
        Element(Button("b")).withProperty(jewel::Control::TemplateKeyKey, std::string("plain")),
        dispatcher);
    auto* keyedButton = dynamic_cast<Button*>(keyed.get());
    REQUIRE(keyedButton != nullptr);
    CHECK(keyedButton->part<Border>("PART_Box") != nullptr);
    CHECK(keyedButton->part<TextBlock>("PART_Label") == nullptr);

    // An instance override wins over both.
    keyedButton->templateOverride(labelTemplate());
    CHECK(keyedButton->part<TextBlock>("PART_Label") != nullptr);
    CHECK(keyedButton->part<Border>("PART_Box") == nullptr);
}

TEST_CASE("A registry change rebuilds the instance on the next reconcile", "[template]") {
    RegistryGuard guard;
    jewel::TemplateRegistry& registry = jewel::defaultTemplateRegistry();
    Dispatcher dispatcher;
    const Element element = Element(Button("x"));
    Ref<Widget> widget = mount(element, dispatcher);
    auto* button = dynamic_cast<Button*>(widget.get());
    REQUIRE(button != nullptr);
    REQUIRE_FALSE(button->hasTemplateInstance());

    registry.add(Button::typeTag(), "", labelTemplate());
    Reconciler reconciler;
    reconciler.reconcile(element, *button);
    CHECK(button->hasTemplateInstance());
    REQUIRE(button->part<TextBlock>("PART_Label") != nullptr);
}

TEST_CASE("A control without a template keeps painting itself", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    Ref<Widget> widget = mount(Element(Button("plain")), dispatcher);
    auto* button = dynamic_cast<Button*>(widget.get());
    REQUIRE(button != nullptr);
    // No template resolves, so the control is its own visual tree and owns no parts.
    CHECK_FALSE(button->hasTemplateInstance());
    CHECK(button->part<TextBlock>("PART_Label") == nullptr);
}
