// 控件模板（设计 05 §7.3/§7.5）：控件可以由代码之外的 `Element` 树来绘制，
// 模板绑定沿用声明式绑定所用的观察者路径保持各部分同步，
// 替换模板则会干净地解除旧实例。

#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/search_box.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/properties.hpp>
#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/templates/template_registry.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>
#include <string>

#include "ui/reconciler.hpp"
#include "ui/widget_internal.hpp"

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

struct TemplateProbe final : jewel::Component {
    explicit TemplateProbe(Dispatcher& dispatcher) : Component(dispatcher) {}
    jewel::TypeId typeId() const noexcept override { return typeIdOf<TemplateProbe>(); }
    JEWEL_INSTANCE_FACTORY(TemplateProbe)
    static inline int mounts = 0;
    static inline int unmounts = 0;
    Element build() override { return TextBlock("child"); }
    void onMounted() override {
        REQUIRE(children().size() == 1);
        CHECK(children().front()->isLoaded());
        ++mounts;
    }
    void onUnmounted() override {
        CHECK(children().front()->isLoaded());
        ++unmounts;
    }
};

// 最小的按钮外观：一个承载标签的边框，两者都作为部件暴露。
ControlTemplate labelTemplate() {
    namespace p = jewel::properties;
    Element root = Border() | p::Part << "PART_Background" | p::Children << jewel::Elements{
        TextBlock() | p::Key << "label" | p::Part << "PART_Label"
    };
    return ControlTemplate(root)
        .part<Border>("PART_Background")
        .part<TextBlock>("PART_Label")
        .bind(Button::TextProperty, "PART_Label", TextBlock::TextProperty);
}

Ref<Widget> mount(const Element& element, Dispatcher& dispatcher) {
    Reconciler reconciler;
    Ref<Widget> widget = reconciler.mount(element, dispatcher);
    REQUIRE(widget);
    return widget;
}

// 注册表修改是进程级的，因此每个用例开始和结束时都保证它是空的。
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
    // 模板树替换了控件原本自己绘制的内容。
    REQUIRE(button->children().size() == 1);
    auto* background = button->part<Border>("PART_Background");
    auto* label = button->part<TextBlock>("PART_Label");
    REQUIRE(background != nullptr);
    REQUIRE(label != nullptr);
    // 用错误类型查找部件会返回空指针，而不是给出错误的答案。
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
    // 模板实例化时，绑定会推送当前值。
    CHECK(label->text() == "Go");

    button->text("Next");
    CHECK(label->text() == "Next");
    // 仍是同一个控件：模板绑定写入目标属性，并不重建。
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

    Element replacement = Border().children({TextBox() | jewel::properties::Part << "PART_Input"});
    button->templateOverride(
        ControlTemplate(replacement).part<Border>("PART_Frame", false).part<TextBox>("PART_Input"));

    // 旧的树已被移除，因此它的部件不再能解析……
    CHECK(button->part<TextBlock>("PART_Label") == nullptr);
    // ……而新的树已经生效。
    auto* input = button->part<TextBox>("PART_Input");
    REQUIRE(input != nullptr);
    // 旧绑定已被取消订阅：写入控件属性不能触达已销毁的标签
    // （残留订阅会造成释放后使用，而不只是取到错值）。
    CHECK_NOTHROW(button->text("Later"));
    CHECK(input->text().empty());
}

TEST_CASE("Template priority is instance, then keyed registry, then the default", "[template]") {
    RegistryGuard guard;
    jewel::TemplateRegistry& registry = jewel::defaultTemplateRegistry();
    Dispatcher dispatcher;

    // 只有在既没有带键条目、也没有实例覆盖时，注册表默认模板才生效。
    registry.add(Button::typeTag(), "", labelTemplate());
    Ref<Widget> fromDefault = mount(Element(Button("a")), dispatcher);
    auto* defaultButton = dynamic_cast<Button*>(fromDefault.get());
    REQUIRE(defaultButton != nullptr);
    CHECK(defaultButton->hasTemplateInstance());
    REQUIRE(defaultButton->part<TextBlock>("PART_Label") != nullptr);
    CHECK(defaultButton->part<TextBlock>("PART_Label")->text() == "a");

    // 对选择了带键条目的控件而言，带键条目优先于默认模板。
    registry.add(Button::typeTag(),
                 "plain",
                 ControlTemplate(Border() | jewel::properties::Part << "PART_Box").part<Border>("PART_Box"));
    Ref<Widget> keyed = mount(
        Button("b") | jewel::properties::TemplateKey << "plain",
        dispatcher);
    auto* keyedButton = dynamic_cast<Button*>(keyed.get());
    REQUIRE(keyedButton != nullptr);
    CHECK(keyedButton->part<Border>("PART_Box") != nullptr);
    CHECK(keyedButton->part<TextBlock>("PART_Label") == nullptr);

    // 实例覆盖又优先于以上两者。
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

TEST_CASE("Unrelated registry changes preserve the active template and edited content", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    auto& registry = jewel::defaultTemplateRegistry();
    const ControlTemplate content(Border() | jewel::properties::Part << "PART_Content");
    Button prototype("Save");
    prototype.templateKey("editor");
    prototype.content(TextBox("initial"));
    SECTION("instance override takes priority over a matching registration") {
        prototype.templateOverride(content);
    }
    SECTION("keyed registration takes priority over the type default") {
        registry.add(Button::typeTag(), "editor", content);
    }
    SECTION("missing key falls back to the type default") {
        registry.add(Button::typeTag(), "", content);
    }
    const Element element = prototype;
    auto root = mount(element, dispatcher);
    auto& button = dynamic_cast<Button&>(*root);
    REQUIRE(button.children().size() == 1);
    const auto host = button.children().front();
    REQUIRE(host->children().size() == 1);
    const auto editor = host->children().front();
    dynamic_cast<TextBox&>(*editor).text("edited");
    Reconciler reconciler;
    const auto checkEditor = [&] {
        reconciler.reconcile(element, button);
        const auto* current = button.part<Border>("PART_Content");
        REQUIRE(current);
        REQUIRE(current->children().size() == 1);
        CHECK(current == host.get());
        CHECK(current->children().front().get() == editor.get());
        CHECK(dynamic_cast<TextBox&>(*current->children().front()).text() == "edited");
    };
    registry.add(Button::typeTag(), "other", labelTemplate());
    checkEditor();
    REQUIRE(registry.remove(Button::typeTag(), "other"));
    checkEditor();
    if (button.templateOverride().isValid()) {
        registry.add(Button::typeTag(), "editor", labelTemplate());
        checkEditor();
        registry.clear();
        checkEditor();
    } else if (registry.contains(Button::typeTag(), "editor")) {
        registry.add(Button::typeTag(), "", labelTemplate());
        checkEditor();
    }
}

TEST_CASE("A built-in template survives changes to another control type", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    const Element element = jewel::ScrollViewer();
    auto root = mount(element, dispatcher);
    REQUIRE(root->children().size() == 1);
    const auto original = root->children().front();
    jewel::defaultTemplateRegistry().add(Button::typeTag(), "", labelTemplate());
    Reconciler reconciler;
    reconciler.reconcile(element, *root);
    REQUIRE(root->children().size() == 1);
    CHECK(root->children().front().get() == original.get());
}

TEST_CASE("Replacing or removing the selected registry entry updates the template", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    auto& registry = jewel::defaultTemplateRegistry();
    registry.add(Button::typeTag(), "", labelTemplate());
    Button prototype("Save");
    prototype.templateKey("editor");
    const Element element = prototype;
    auto root = mount(element, dispatcher);
    auto& button = dynamic_cast<Button&>(*root);
    REQUIRE(button.part<TextBlock>("PART_Label"));
    Reconciler reconciler;
    registry.add(Button::typeTag(), "editor", ControlTemplate(TextBox() | jewel::properties::Part << "PART_Input"));
    reconciler.reconcile(element, button);
    REQUIRE(button.part<TextBox>("PART_Input"));
    registry.add(Button::typeTag(), "editor", ControlTemplate(Border() | jewel::properties::Part << "PART_Frame"));
    reconciler.reconcile(element, button);
    CHECK(button.part<Border>("PART_Frame"));
    REQUIRE(registry.remove(Button::typeTag(), "editor"));
    reconciler.reconcile(element, button);
    REQUIRE(button.part<TextBlock>("PART_Label"));
    CHECK(button.part<TextBlock>("PART_Label")->text() == "Save");
    registry.clear();
    reconciler.reconcile(element, button);
    CHECK_FALSE(button.hasTemplateInstance());
}

TEST_CASE("Prototype templates survive snapshots, reuse and clearing", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    jewel::defaultTemplateRegistry().add(Button::typeTag(), "label", labelTemplate());
    Button prototype("Save");
    prototype.templateKey("label");
    Ref<Widget> root = mount(Element(prototype), dispatcher);
    auto* button = dynamic_cast<Button*>(root.get());
    REQUIRE(button != nullptr);
    REQUIRE(button->part<TextBlock>("PART_Label") != nullptr);

    Reconciler reconciler;
    prototype.templateOverride(ControlTemplate(TextBox() | jewel::properties::Part << "PART_Input"));
    reconciler.reconcile(Element(prototype), *button);
    auto* input = button->part<TextBox>("PART_Input");
    REQUIRE(input != nullptr);
    input->text("retained");
    reconciler.reconcile(Element(prototype), *button);
    REQUIRE(button->part<TextBox>("PART_Input") == input);
    CHECK(input->text() == "retained");

    prototype.templateOverride(ControlTemplate{});
    reconciler.reconcile(Element(prototype), *button);
    REQUIRE(button->part<TextBlock>("PART_Label") != nullptr);
    CHECK(button->part<TextBlock>("PART_Label")->text() == "Save");
    prototype.templateKey("");
    reconciler.reconcile(Element(prototype), *button);
    CHECK_FALSE(button->hasTemplateInstance());
}

TEST_CASE("A template cannot displace an internal editor", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    jewel::SearchBox box("query");
    box.templateOverride(ControlTemplate(Element(Border())));
    auto root = mount(Element(box), dispatcher);
    REQUIRE(root);
    REQUIRE(root->children().size() == 1);
    auto* editor = dynamic_cast<TextBox*>(root->children().front().get());
    REQUIRE(editor);
    CHECK(editor->text() == "query");
}

TEST_CASE("Only installed template components receive lifecycle callbacks", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    Button button(dispatcher);
    TemplateProbe::mounts = TemplateProbe::unmounts = 0;
    jewel::detail::WidgetAccess::setLoaded(button, true);
    const Element probe = TemplateProbe(dispatcher);
    button.templateOverride(ControlTemplate(probe).part<Border>("missing"));
    CHECK(TemplateProbe::mounts == 0);
    CHECK(TemplateProbe::unmounts == 0);
    button.templateOverride(ControlTemplate(probe));
    REQUIRE(button.children().size() == 1);
    const auto installed = button.children().front();
    CHECK(TemplateProbe::mounts == 1);
    button.templateOverride(ControlTemplate(probe).part<Border>("missing"));
    CHECK(installed->isLoaded());
    CHECK(TemplateProbe::mounts == 1);
    CHECK(TemplateProbe::unmounts == 0);
    button.templateOverride(labelTemplate());
    CHECK_FALSE(installed->isLoaded());
    CHECK_FALSE(installed->children().front()->isLoaded());
    CHECK(TemplateProbe::unmounts == 1);
    jewel::detail::WidgetAccess::setLoaded(button, false);
    CHECK(TemplateProbe::unmounts == 1);
}

TEST_CASE("Loaded template hosts propagate attachment and disconnect retained content", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    jewel::Property<float> source{0.25f};
    Border parent(dispatcher);
    jewel::detail::WidgetAccess::setLoaded(parent, true);
    Border prototype;
    prototype.templateOverride(ControlTemplate(Border() | jewel::properties::Part << "PART_Content"));
    prototype.children({TextBox() | jewel::properties::Opacity << jewel::bindTwoWay(source)});
    Reconciler reconciler;
    reconciler.reconcileChild(Element(prototype), parent);
    REQUIRE(parent.children().size() == 1);
    const auto owner = parent.children().front();
    REQUIRE(owner->children().size() == 1);
    const auto host = owner->children().front();
    REQUIRE(host->children().size() == 1);
    const auto editor = host->children().front();
    CHECK(owner->isLoaded());
    CHECK(host->isLoaded());
    CHECK(editor->isLoaded());
    REQUIRE(editor->opacity() == 0.25f);

    reconciler.reconcileChild({}, parent);
    CHECK_FALSE(owner->isLoaded());
    CHECK_FALSE(host->isLoaded());
    CHECK_FALSE(editor->isLoaded());
    source.set(0.75f);
    CHECK(editor->opacity() == 0.25f);
    editor->opacity(0.5f);
    CHECK(source.get() == 0.75f);

    jewel::detail::WidgetAccess::setChildren(parent, {owner});
    CHECK(editor->isLoaded());
    CHECK(editor->opacity() == 0.75f);
    editor->opacity(0.125f);
    CHECK(source.get() == 0.125f);
    jewel::detail::WidgetAccess::setChildren(parent, {});
}

TEST_CASE("Mounted template snapshots round trip only declared content", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    Border prototype;
    prototype.templateOverride(ControlTemplate(
        Border().children({Border() | jewel::properties::Part << "PART_Content"})));
    prototype.children({TextBlock("body")});
    auto root = mount(Element(prototype), dispatcher);
    REQUIRE(root);
    const Element snapshot = *root;
    REQUIRE(snapshot.children().size() == 1);
    CHECK(snapshot.children().front().type() == TextBlock::typeTag());
    auto copy = mount(snapshot, dispatcher);
    auto* outer = dynamic_cast<Border*>(copy.get());
    REQUIRE(outer);
    auto* host = outer->part<Border>("PART_Content");
    REQUIRE(host);
    REQUIRE(host->children().size() == 1);
    auto* text = dynamic_cast<TextBlock*>(host->children().front().get());
    REQUIRE(text);
    CHECK(text->text() == "body");
}

TEST_CASE("Nested content redirection preserves the declaring template's part scope", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    Element frame = Border().children({Border() | jewel::properties::Part << "PART_Content"});
    jewel::defaultTemplateRegistry().add(
        Border::typeTag(), "nested", ControlTemplate(frame | jewel::properties::Part << "PART_Label"));
    Border nested;
    nested.templateKey("nested");
    nested.children({TextBlock() | jewel::properties::Part << "PART_Label"});
    Button prototype("Outer");
    prototype.templateOverride(ControlTemplate(Element(nested) | jewel::properties::Part << "PART_Nested")
                                   .part<TextBlock>("PART_Label")
                                   .bind(Button::TextProperty, "PART_Label", TextBlock::TextProperty));
    Ref<Widget> root = mount(Element(prototype), dispatcher);
    auto* button = dynamic_cast<Button*>(root.get());
    REQUIRE(button != nullptr);
    auto* container = button->part<Border>("PART_Nested");
    REQUIRE(container != nullptr);
    REQUIRE(container->part<Border>("PART_Label") != nullptr);
    auto* label = button->part<TextBlock>("PART_Label");
    REQUIRE(label != nullptr);
    CHECK(label->parent() == container->part<Border>("PART_Content"));
    CHECK(label->text() == "Outer");
    CHECK(button->part<Border>("PART_Content") == nullptr);
}

TEST_CASE("Rejected templates preserve the live tree and its bindings", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    Ref<Widget> root = mount(Element(Button("Before")), dispatcher);
    auto* button = dynamic_cast<Button*>(root.get());
    REQUIRE(button != nullptr);
    button->templateOverride(labelTemplate());
    auto* label = button->part<TextBlock>("PART_Label");
    REQUIRE(label != nullptr);
    SECTION("missing required part") {
        button->templateOverride(ControlTemplate(Element(Border())).part<TextBlock>("PART_Label"));
    }
    SECTION("wrong part type") {
        button->templateOverride(ControlTemplate(Border() | jewel::properties::Part << "PART_Label")
                                     .part<TextBlock>("PART_Label"));
    }
    SECTION("duplicate name") {
        Element tree = Border().children({TextBlock() | jewel::properties::Part << "PART_Label"});
        button->templateOverride(ControlTemplate(tree | jewel::properties::Part << "PART_Label"));
    }
    SECTION("binding without a target") {
        button->templateOverride(ControlTemplate(Element(Border()))
                                     .bind(Button::TextProperty, "PART_Label", TextBlock::TextProperty));
    }
    SECTION("binding target inside replaceable content") {
        Element host = Border().children({TextBlock() | jewel::properties::Part << "PART_Label"});
        button->templateOverride(ControlTemplate(host | jewel::properties::Part << "PART_Content")
                                     .bind(Button::TextProperty, "PART_Label", TextBlock::TextProperty));
    }
    REQUIRE(button->part<TextBlock>("PART_Label") == label);
    button->text("After");
    CHECK(label->text() == "After");
}

TEST_CASE("Direct template changes move live content without remounting", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    jewel::Property<float> source{0.25f};
    TemplateProbe::mounts = TemplateProbe::unmounts = 0;
    Border prototype;
    prototype.children({TextBox("initial") | jewel::properties::Opacity << jewel::bind(source),
                        Element(TemplateProbe(dispatcher))});
    auto root = mount(Element(prototype), dispatcher);
    auto& owner = dynamic_cast<Border&>(*root);
    jewel::detail::WidgetAccess::setLoaded(owner, true);
    REQUIRE(root->children().size() == 2);
    const auto editor = root->children()[0];
    const auto probe = root->children()[1];
    dynamic_cast<TextBox&>(*editor).text("edited");
    const auto check = [&](Widget* host) {
        REQUIRE(host);
        REQUIRE(host->children().size() == 2);
        CHECK(host->children()[0] == editor);
        CHECK(host->children()[1] == probe);
        CHECK(editor->parent() == host);
        CHECK(editor->isLoaded());
        CHECK(dynamic_cast<TextBox&>(*editor).text() == "edited");
        CHECK(TemplateProbe::mounts == 1);
        CHECK(TemplateProbe::unmounts == 0);
    };
    owner.templateOverride(ControlTemplate(Border() | jewel::properties::Part << "PART_Content"));
    check(owner.part<Border>("PART_Content"));
    const auto old = root->children().front();
    owner.templateOverride(ControlTemplate(Element(Border())).part<Border>("missing"));
    check(old.get());
    Element frame = Border().children({Border() | jewel::properties::Part << "PART_Content",
                                       Border() | jewel::properties::Part << "PART_Items"});
    owner.templateOverride(ControlTemplate(frame));
    check(owner.part<Border>("PART_Items"));
    CHECK(old->children().empty());
    CHECK_FALSE(old->isLoaded());
    source.set(0.5f);
    CHECK(editor->opacity() == 0.5f);
    owner.templateOverride(ControlTemplate{});
    check(root.get());
    owner.templateOverride(ControlTemplate(Element(TextBlock("visual"))));
    CHECK_FALSE(editor->isLoaded());
    CHECK_FALSE(probe->isLoaded());
    CHECK(TemplateProbe::unmounts == 1);
    source.set(0.75f);
    CHECK(editor->opacity() == 0.5f);
    owner.templateOverride(ControlTemplate{});
    CHECK(root->children().empty());
}

TEST_CASE("Registry changes preserve edited content across nested hosts and removal", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    auto& registry = jewel::defaultTemplateRegistry();
    const ControlTemplate content(Border() | jewel::properties::Part << "PART_Content");
    registry.add(Button::typeTag(), "editor", content);
    Button prototype;
    prototype.templateKey("editor");
    prototype.content(TextBox("initial"));
    const Element element = prototype;
    auto root = mount(element, dispatcher);
    auto& button = dynamic_cast<Button&>(*root);
    auto* host = button.part<Border>("PART_Content");
    REQUIRE(host);
    REQUIRE(host->children().size() == 1);
    const auto editor = host->children().front();
    dynamic_cast<TextBox&>(*editor).text("edited");

    Border nested;
    nested.templateOverride(content);
    registry.add(Button::typeTag(), "editor", ControlTemplate(Element(nested) | jewel::properties::Part << "PART_Items"));
    Reconciler reconciler;
    reconciler.reconcile(element, button);
    auto* outer = button.part<Border>("PART_Items");
    REQUIRE(outer);
    auto* inner = outer->part<Border>("PART_Content");
    REQUIRE(inner);
    REQUIRE(outer->children().size() == 1);
    CHECK(outer->children().front().get() == inner);
    REQUIRE(inner->children().size() == 1);
    CHECK(inner->children().front() == editor);
    REQUIRE(registry.remove(Button::typeTag(), "editor"));
    reconciler.reconcile(element, button);
    REQUIRE(root->children().size() == 1);
    CHECK(root->children().front() == editor);
    CHECK(dynamic_cast<TextBox&>(*editor).text() == "edited");
}

TEST_CASE("Fixed size buttons switch body recording with template ownership", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    auto root = mount(Element(Button("Save")), dispatcher);
    auto& button = dynamic_cast<Button&>(*root);
    const auto draws = [&] {
        jewel::detail::measureWidget(button, {150, 60});
        jewel::detail::arrangeWidget(button, {0, 0, 150, 60});
        jewel::detail::paintCommandEstimate(button);
        return button.ownDisplayList().drawCount();
    };
    REQUIRE(draws() > 0);
    button.templateOverride(labelTemplate());
    CHECK(draws() == 0);
    const auto version = button.paintVersion();
    button.templateOverride(ControlTemplate(Element(Border())).part<Border>("missing"));
    CHECK(button.paintVersion() == version);
    button.templateOverride(ControlTemplate(Element(Border())));
    CHECK(button.paintVersion() == version);
    CHECK(draws() == 0);
    button.templateOverride(ControlTemplate{});
    CHECK(draws() > 0);
}

TEST_CASE("A control without a template keeps painting itself", "[template]") {
    RegistryGuard guard;
    Dispatcher dispatcher;
    Ref<Widget> widget = mount(Element(Button("plain")), dispatcher);
    auto* button = dynamic_cast<Button*>(widget.get());
    REQUIRE(button != nullptr);
    // 没有模板可解析，因此控件本身就是它的视觉树，也不持有任何部件。
    CHECK_FALSE(button->hasTemplateInstance());
    CHECK(button->part<TextBlock>("PART_Label") == nullptr);
}
