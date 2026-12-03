// 控件模板（设计 05 §7.3/§7.5）：控件可以由代码之外的 `Element` 树来绘制，
// 模板绑定沿用声明式绑定所用的观察者路径保持各部分同步，
// 替换模板则会干净地解除旧实例。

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

// 最小的按钮外观：一个承载标签的边框，两者都作为部件暴露。
ControlTemplate labelTemplate() {
    // 构建器的 `children()` 会覆盖 `Element` 的取值器，因此先搭好框架，
    // 之后再给它命名。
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

    Element replacement = Border().children({Element(TextBox()).withPart("PART_Input")});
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
                 ControlTemplate(Element(Border()).withPart("PART_Box")).part<Border>("PART_Box"));
    Ref<Widget> keyed = mount(
        Element(Button("b")).withProperty(jewel::Control::TemplateKeyKey, std::string("plain")),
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
