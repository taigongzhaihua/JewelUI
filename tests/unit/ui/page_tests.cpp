// 页面容器（设计 05 §7.2）：标题、内边距与内容布局。

#include <catch_amalgamated.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/page.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/element.hpp>
#include <jewel/ui/widget.hpp>

#include <string>

#include <render/api/scene.hpp>

#include "ui/reconciler.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_internal.hpp"

using jewel::Button;
using jewel::Column;
using jewel::Control;
using jewel::Dispatcher;
using jewel::Element;
using jewel::Page;
using jewel::Rect;
using jewel::Ref;
using jewel::Widget;
using jewel::detail::Reconciler;

namespace {

constexpr float kWidth = 300.0f;

} // namespace

TEST_CASE("A page carries a title and lays out its content inside padding", "[page]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    Page prototype;
    prototype.title("通用");
    prototype.padding(jewel::Thickness::all(12.0f));
    prototype.children({Element(Button("内容"))});

    Ref<Widget> root = reconciler.mount(Column().children({Element(prototype)}), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{kWidth, 200.0f});
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, kWidth, 200.0f});
    REQUIRE(root->children().size() == 1);
    auto* page = dynamic_cast<Page*>(root->children()[0].get());
    REQUIRE(page != nullptr);
    CHECK(page->title() == "通用");

    REQUIRE(page->children().size() == 1);
    auto* button = dynamic_cast<Button*>(page->children()[0].get());
    REQUIRE(button != nullptr);
    // 内容在 padding 盒里铺满：左上角从 12 DIP 开始，宽度扣掉两侧内边距。
    const Rect content = button->layoutBounds();
    CHECK(content.x == 12.0f);
    CHECK(content.y == 12.0f);
    CHECK(content.width == kWidth - 24.0f);
    CHECK(page->layoutBounds().height == content.height + 24.0f);

    // 标题是属性键：元素重建后取值仍在。
    Ref<Widget> pageRoot = reconciler.mount(
        Column().children({Element(Page()).withProperty(Page::TitleProperty, std::string("设置"))}),
        dispatcher);
    REQUIRE(pageRoot);
    REQUIRE(pageRoot->children().size() == 1);
    auto* titled = dynamic_cast<Page*>(pageRoot->children()[0].get());
    REQUIRE(titled != nullptr);
    CHECK(titled->title() == "设置");
}

TEST_CASE("A page paints an explicit background", "[page]") {
    Dispatcher dispatcher;
    Reconciler reconciler;
    const jewel::Color color = jewel::Color::fromArgb(0xFF203040);
    Ref<Widget> root = reconciler.mount(
        Column().children({Element(Page())
                               .withProperty(Control::BackgroundProperty,
                                             jewel::Brush(jewel::SolidBrush{color}))
                               .withProperty(jewel::Widget::MinHeightProperty, 80.0f)}),
        dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, jewel::Size{kWidth, 120.0f});
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, kWidth, 120.0f});
    REQUIRE(root->children().size() == 1);
    const Rect pageBounds = root->children()[0]->layoutBounds();
    CHECK(pageBounds.width == kWidth);
    CHECK(pageBounds.height == 80.0f);

    jewel::detail::SceneBuildOptions options;
    options.viewport = {kWidth, 120.0f};
    jewel::detail::SceneComposer composer;
    bool painted = false;
    for (const jewel::render::ShapeItem& item : composer.build(*root, options).items) {
        if (item.paint == jewel::render::ShapePaint::Fill &&
            item.shape.bounds() == Rect{0.0f, 0.0f, kWidth, 80.0f}) {
            painted = true;
            break;
        }
    }
    CHECK(painted);
}
