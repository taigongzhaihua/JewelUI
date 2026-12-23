// 自定义模板的黄金检查（设计 05 §7.3/§7.5、S4.7）。
//
// 模板实例替换控件自带的视觉：`Control::paintsOwnVisual()` 在有模板时返回 false，因此
// 按钮不再画自己的主色药丸，画面完全来自模板树。用例把同一个按钮渲染两份——一份套模板、
// 一份用内置外观——用像素证明替换真的发生了，而且模板的部件接上了控件的属性。
//
// @par 为什么比较颜色而不是结构
// §7.5 的回归要求是"换模板不改逻辑"，结构由 `[template]` 单测覆盖；这里验证的是渲染结果
// 确实换了来源，两者互补。

#include <catch_amalgamated.hpp>

#include <jewel/style/color_role.hpp>
#include <jewel/style/theme.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/templates/control_template.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/properties.hpp>

#include "support/design_guard.hpp"
#include "support/golden_fixture.hpp"
#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"

namespace {

using namespace jewel::golden;

using jewel::Border;
using jewel::Brush;
using jewel::Button;
using jewel::Column;
using jewel::ControlTemplate;
using jewel::Dispatcher;
using jewel::Element;
using jewel::Ref;
using jewel::TextBlock;
using jewel::Thickness;
using jewel::Widget;
using jewel::detail::Reconciler;

constexpr std::uint32_t kSize = 320;

// 徽章式模板：一片容器色底 + 一段从控件文本绑定来的标签。
ControlTemplate badgeTemplate(const Brush& fill) {
    Element root = Border()
                       .background(fill)
                       .padding(Thickness::symmetric(24.0f, 12.0f))
                       .children({TextBlock() | jewel::properties::Part << "PART_Label"});
    root = root | jewel::properties::Part << "PART_Background";
    return ControlTemplate(root)
        .part<Border>("PART_Background")
        .part<TextBlock>("PART_Label")
        .bind(Button::TextProperty, "PART_Label", TextBlock::TextProperty);
}

int byteOf(float linear) {
    return static_cast<int>(jewel::srgbFromLinear(linear) * 255.0f + 0.5f);
}

// 按钮填充左侧、避开文字与圆角的采样点。
jewel::Point fillPoint(const Widget& widget) {
    const jewel::Rect bounds = widget.layoutBounds();
    return jewel::Point{bounds.x + 12.0f, bounds.y + bounds.height * 0.5f};
}

} // namespace

TEST_CASE("A custom template replaces the control's own visuals", "[golden][ui]") {
    JEWEL_SKIP_UNLESS_MD3();
    jewel::golden::Fixture& target = fixture();
    if (!target.ready()) {
        return;
    }

    const jewel::Theme theme = jewel::Theme::light();
    const Brush sheet = theme.brush(jewel::style::ColorRole::Surface);
    const Brush badge = theme.brush(jewel::style::ColorRole::TertiaryContainer);

    Dispatcher dispatcher;
    Reconciler reconciler;
    Ref<Widget> root = reconciler.mount(
        Border()
            .background(sheet)
            .children({Column()
                           .spacing(12.0f)
                           .padding(Thickness::all(16.0f))
                           .children({Element(Button("Custom")), Element(Button("Built-in"))})}),
        dispatcher);
    REQUIRE(root);
    REQUIRE(root->children().size() == 1);
    const std::span<const Ref<Widget>> buttons = root->children()[0]->children();
    REQUIRE(buttons.size() == 2);
    Button* templated = dynamic_cast<Button*>(buttons[0].get());
    Button* builtIn = dynamic_cast<Button*>(buttons[1].get());
    REQUIRE(templated != nullptr);
    REQUIRE(builtIn != nullptr);

    templated->templateOverride(badgeTemplate(badge));
    // 模板实例一旦生成，控件就不再绘制自身外观。
    CHECK(templated->hasTemplateInstance());
    CHECK(builtIn->hasTemplateInstance() == false);

    jewel::detail::measureWidget(*root, jewel::Size{static_cast<float>(kSize),
                                                    static_cast<float>(kSize)});
    jewel::detail::arrangeWidget(*root, jewel::Rect{0.0f, 0.0f, static_cast<float>(kSize),
                                                    static_cast<float>(kSize)});

    jewel::detail::SceneBuildOptions options;
    options.viewport = {static_cast<float>(kSize), static_cast<float>(kSize)};
    jewel::detail::SceneComposer composer;
    const Image image = fixture().render(composer.build(*root, options), kSize, 1.0f);
    dump(image, "ui_custom_template");

    // 套模板的那个按钮露出模板的容器色，而不是按钮自己的主色。
    const jewel::Point templatedFill = fillPoint(*templated);
    const jewel::Point builtInFill = fillPoint(*builtIn);
    const auto channel = [&image](const jewel::Point& point, int component) {
        return image.channel(static_cast<int>(point.x), static_cast<int>(point.y), component);
    };
    const jewel::Color container =
        theme.color(jewel::style::ColorRole::TertiaryContainer);
    const jewel::Color primary = theme.color(jewel::style::ColorRole::Primary);
    CHECK(std::abs(channel(templatedFill, 0) - byteOf(container.r)) <= 6);
    CHECK(std::abs(channel(templatedFill, 1) - byteOf(container.g)) <= 6);
    CHECK(std::abs(channel(builtInFill, 0) - byteOf(primary.r)) <= 6);
    CHECK(std::abs(channel(builtInFill, 1) - byteOf(primary.g)) <= 6);

    // 模板部件确实接到了控件的文本：按钮范围内出现与底色明显不同的字形像素。
    const jewel::Rect bounds = templated->layoutBounds();
    std::uint64_t ink = 0;
    for (int y = static_cast<int>(bounds.y); y < static_cast<int>(bounds.bottom()); ++y) {
        for (int x = static_cast<int>(bounds.x); x < static_cast<int>(bounds.right()); ++x) {
            if (std::abs(image.channel(x, y, 0) - channel(templatedFill, 0)) > 40) {
                ++ink;
            }
        }
    }
    CHECK(ink > 20);
}
