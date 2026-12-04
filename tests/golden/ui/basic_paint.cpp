// UI 绘制管线的黄金检查：控件树先录制为显示列表，再组装成场景并离屏渲染，因此
// 顺序、裁剪与组不透明度都在真实像素上验证，而不是在场景结构上验证。

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/ellipse_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>

#include "support/golden_fixture.hpp"
#include "support/ui_probes.hpp"
#include "ui/scene_builder.hpp"

using jewel::BoxShape;
using jewel::Brush;
using jewel::Color;
using jewel::Dispatcher;
using jewel::PaintContext;
using jewel::Rect;
using jewel::Size;
using jewel::rectShape;
using jewel::Ref;
using jewel::Shape;
using jewel::SolidBrush;
using jewel::Widget;
using jewel::detail::SceneBuildOptions;
using jewel::detail::SceneComposer;
using jewel::render::SceneSnapshot;
using jewel::test::PaintProbe;

namespace {

using BoxProbe = PaintProbe;
using LayerStack = jewel::test::StackPanel;

SceneSnapshot paint(Widget& root) {
    SceneBuildOptions options;
    options.viewport = {static_cast<float>(jewel::golden::kTargetSize),
                        static_cast<float>(jewel::golden::kTargetSize)};
    SceneComposer composer;
    return composer.build(root, options);
}

} // namespace

TEST_CASE("Widget paint order decides what covers what", "[golden][ui]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    LayerStack root(dispatcher);
    Ref<BoxProbe> red(new BoxProbe(dispatcher,
                                   rectShape(Rect{0.0f, 0.0f, 64.0f, 64.0f}),
                                   SolidBrush{Color::fromArgb(0xFFFF0000)}));
    Ref<BoxProbe> white(new BoxProbe(dispatcher,
                                     rectShape(Rect{32.0f, 32.0f, 64.0f, 64.0f}),
                                     SolidBrush{Color::fromArgb(0xFFFFFFFF)}));
    root.add(red);
    root.add(white);
    jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, 128.0f, 128.0f});

    const jewel::golden::Image image = fixture.render(paint(root));
    jewel::golden::dump(image, "ui_paint_order");

    // 只有红盒的位置由红色胜出；重叠区归后绘制的白盒。
    CHECK(image.channel(16, 16, 0) > 200);
    CHECK(image.channel(16, 16, 1) < 40);
    CHECK(image.channel(48, 48, 0) > 200);
    CHECK(image.channel(48, 48, 1) > 200);
    CHECK(image.channel(48, 48, 2) > 200);
}

TEST_CASE("clipToBounds keeps the child inside its parent", "[golden][ui]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Ref<LayerStack> root(new LayerStack(dispatcher));
    Ref<BoxProbe> fill(new BoxProbe(dispatcher,
                                    rectShape(Rect{0.0f, 0.0f, 128.0f, 128.0f}),
                                    SolidBrush{Color::fromArgb(0xFFFFFFFF)}));
    root->add(fill);
    root->clipToBounds(true);
    jewel::detail::arrangeWidget(*root, Rect{16.0f, 16.0f, 64.0f, 64.0f});
    jewel::detail::arrangeWidget(*fill, Rect{0.0f, 0.0f, 64.0f, 64.0f});

    const jewel::golden::Image image = fixture.render(paint(*root));
    jewel::golden::dump(image, "ui_layout_clip");

    CHECK(image.mask(24, 24) > 0.95);
    CHECK(image.mask(72, 72) > 0.95);
    // 父盒子之外子控件的绘制被裁掉。
    CHECK(image.mask(8, 8) < 0.05);
    CHECK(image.mask(88, 88) < 0.05);
    CHECK(image.mask(24, 88) < 0.05);
}

TEST_CASE("A shape clip cuts the painted geometry, not just its bounds", "[golden][ui]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Ref<LayerStack> root(new LayerStack(dispatcher));
    Ref<BoxProbe> fill(new BoxProbe(dispatcher, Size{128.0f, 128.0f}));
    root->add(fill);
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 128.0f, 128.0f});
    jewel::detail::arrangeWidget(*fill, Rect{0.0f, 0.0f, 128.0f, 128.0f});

    // 圆裁剪：半径 40、圆心 (64, 64)。方块铺满整幅，因此留下来的刚好是圆面积。
    jewel::EllipseShape circle;
    circle.bounds = Rect{24.0f, 24.0f, 80.0f, 80.0f};
    root->clip(static_cast<Shape>(circle));

    const jewel::golden::Image image = fixture.render(paint(*root));
    jewel::golden::dump(image, "ui_shape_clip");

    CHECK(image.area() == Catch::Approx(3.14159265 * 40.0 * 40.0).epsilon(0.03));
    CHECK(image.mask(64, 64) > 0.95);
    // 方块延伸到整幅，但圆之外（四角）必须没有像素。
    CHECK(image.mask(8, 8) < 0.05);
    CHECK(image.mask(120, 120) < 0.05);
    CHECK(image.mask(64, 8) < 0.05);
    // 圆的边界内侧仍然是实心的。
    CHECK(image.mask(64, 28) > 0.9);
}

TEST_CASE("Group opacity fades the whole subtree once", "[golden][ui]") {
    jewel::golden::Fixture& fixture = jewel::golden::fixture();
    if (!fixture.ready()) {
        return;
    }

    Dispatcher dispatcher;
    Ref<LayerStack> root(new LayerStack(dispatcher));
    Ref<BoxProbe> fill(new BoxProbe(dispatcher,
                                    rectShape(Rect{0.0f, 0.0f, 96.0f, 96.0f}),
                                    SolidBrush{Color::fromArgb(0xFFFFFFFF)}));
    root->add(fill);
    root->opacity(0.5f);
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 128.0f, 128.0f});

    const jewel::golden::Image image = fixture.render(paint(*root));
    jewel::golden::dump(image, "ui_group_opacity");

    // 线性空间下覆盖一半：得到 0.5 的 sRGB 编码值，而不是 0.5 * 255。
    jewel::golden::checkChannel(image.channel(48, 48, 0), 0.5f, 3);
    CHECK(image.mask(120, 120) < 0.05);
}
