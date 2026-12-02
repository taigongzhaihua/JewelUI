// Golden checks for the UI paint pipeline: a widget tree is recorded into display
// lists, assembled into a scene and rendered off-screen, so ordering, clipping and
// group opacity are verified on real pixels instead of on the scene structures.

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>
#include <string>
#include <utility>
#include <vector>

#include "support/golden_fixture.hpp"
#include "ui/scene_builder.hpp"

using jewel::BoxShape;
using jewel::Brush;
using jewel::Color;
using jewel::Dispatcher;
using jewel::PaintContext;
using jewel::Rect;
using jewel::Ref;
using jewel::Shape;
using jewel::SolidBrush;
using jewel::Widget;
using jewel::detail::SceneBuildOptions;
using jewel::detail::SceneComposer;
using jewel::render::SceneSnapshot;

namespace {

Shape rectShape(Rect rect) {
    BoxShape box;
    box.size = {rect.x + rect.width, rect.y + rect.height};
    box.edgeInsets = {rect.x, rect.y, 0.0f, 0.0f};
    return static_cast<Shape>(box);
}

/// Paints one fixed shape in its own space, whatever slot it was arranged in.
class BoxProbe : public Widget {
public:
    BoxProbe(Dispatcher& dispatcher, Shape shape, Brush brush)
        : Widget(dispatcher), shape_(std::move(shape)), brush_(std::move(brush)) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<BoxProbe>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

protected:
    void paint(PaintContext& context) override { context.drawShape(shape_, brush_); }

private:
    Shape shape_;
    Brush brush_;
};

/// Arranges every child into its own slot, which is all the golden cases need.
class LayerStack : public Widget {
public:
    explicit LayerStack(Dispatcher& dispatcher) : Widget(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<LayerStack>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    LayerStack& add(Ref<Widget> child) {
        std::vector<Ref<Widget>> next(children().begin(), children().end());
        next.push_back(std::move(child));
        setChildren(std::move(next));
        return *this;
    }

protected:
    void arrange(Rect finalRect) override {
        // Children live in this widget's coordinates, so their slot starts at the
        // local origin whatever the parent's placement is.
        const Rect local{0.0f, 0.0f, finalRect.width, finalRect.height};
        for (const Ref<Widget>& child : children()) {
            jewel::detail::arrangeWidget(*child, local);
        }
    }
};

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

    // Where only the red box is, red wins; the overlap belongs to the later one.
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
    // Outside the parent's box the child's paint is cut away.
    CHECK(image.mask(8, 8) < 0.05);
    CHECK(image.mask(88, 88) < 0.05);
    CHECK(image.mask(24, 88) < 0.05);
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

    // Half covered in linear space: the sRGB encoding of 0.5, not 0.5 * 255.
    jewel::golden::checkChannel(image.channel(48, 48, 0), 0.5f, 3);
    CHECK(image.mask(120, 120) < 0.05);
}
