#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/blur_brush.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/shadow_style.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/text/text_style.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>
#include <filesystem>
#include <string>
#include <vector>

#include "support/test_font.hpp"
#include "support/ui_probes.hpp"
#include "render/api/scene_builder.hpp"
#include "text/glyph_cache.hpp"
#include "text/text_scene.hpp"
#include "ui/scene_builder.hpp"
#include "support/design_guard.hpp"

using jewel::AcrylicBrush;
using jewel::Bitmap;
using jewel::BlurBrush;
using jewel::Border;
using jewel::BorderEdge;
using jewel::BorderStyle;
using jewel::BoxShape;
using jewel::Brush;
using jewel::Color;
using jewel::CornerRadii;
using jewel::Dispatcher;
using jewel::DisplayList;
using jewel::DisplayListKey;
using jewel::EdgeMode;
using jewel::ImageBrush;
using jewel::PaintCommand;
using jewel::PaintCommandKind;
using jewel::PaintContext;
using jewel::Point;
using jewel::Rect;
using jewel::rectShape;
using jewel::Ref;
using jewel::ShadowStyle;
using jewel::Shape;
using jewel::Size;
using jewel::SolidBrush;
using jewel::StrokeStyle;
using jewel::TextLayout;
using jewel::TextStyle;
using jewel::Transform2D;
using jewel::Widget;
using jewel::detail::SceneBuildOptions;
using jewel::detail::SceneComposer;
using jewel::test::PaintProbe;
using jewel::test::testFontPath;

namespace {

using StackProbe = jewel::test::StackPanel;

Brush white() {
    return SolidBrush{Color{1.0f, 1.0f, 1.0f, 1.0f}};
}

Brush red() {
    return SolidBrush{Color{1.0f, 0.0f, 0.0f, 1.0f}};
}

SceneBuildOptions options() {
    SceneBuildOptions build;
    build.viewport = {100.0f, 100.0f};
    return build;
}


} // namespace

TEST_CASE("Paint commands record geometry, paint and damage", "[paint]") {
    PaintContext context(Size{100.0f, 100.0f}, 1.0f);
    context.drawShape(rectShape(Rect{10.0f, 10.0f, 20.0f, 20.0f}), white());

    StrokeStyle stroke;
    stroke.width = 2.0f;
    stroke.brush = red();
    context.drawShape(rectShape(Rect{40.0f, 10.0f, 20.0f, 20.0f}), white(), stroke);

    const DisplayList list = context.finish();
    REQUIRE(list.size() == 2);
    CHECK(list.drawCount() == 2);
    CHECK(list[0].kind == PaintCommandKind::Shape);
    CHECK_FALSE(list[0].stroked);
    CHECK(list[0].brush.asSolid() != nullptr);
    CHECK(list[1].stroked);
    CHECK(list[1].stroke.width == Catch::Approx(2.0f));
    CHECK(list[1].stroke.brush.asSolid()->color.r == Catch::Approx(1.0f));

    // 损伤区域覆盖两个矩形；描边在各自盒子四周再扩展半个线宽。
    const Rect damage = list.damage();
    CHECK(damage.x == Catch::Approx(10.0f));
    CHECK(damage.y == Catch::Approx(9.0f));
    CHECK(damage.right() == Catch::Approx(61.0f));
    CHECK(damage.bottom() == Catch::Approx(31.0f));

    // `finish()` 交出录制结果，并把上下文清空。
    CHECK(context.finish().empty());
    CHECK(context.clipDepth() == 0);
    CHECK(context.layerDepth() == 0);
}

TEST_CASE("Shadows record their style and widen the damage", "[paint]") {
    PaintContext context(Size{100.0f, 100.0f}, 1.0f);

    ShadowStyle shadow;
    shadow.color = Color{0.0f, 0.0f, 0.0f, 0.5f};
    shadow.blurRadius = 8.0f;
    shadow.offset = Point{2.0f, 4.0f};
    context.drawShadow(rectShape(Rect{20.0f, 20.0f, 40.0f, 40.0f}), shadow);

    // 全透明的样式不记录指令。
    context.drawShadow(rectShape(Rect{0.0f, 0.0f, 10.0f, 10.0f}), ShadowStyle{});

    const DisplayList list = context.finish();
    REQUIRE(list.size() == 1);
    CHECK(list[0].kind == PaintCommandKind::Shadow);
    CHECK(list[0].shadow.color.a == Catch::Approx(0.5f));
    CHECK(list[0].shadow.blurRadius == Catch::Approx(8.0f));
    CHECK(list[0].shadow.offset.y == Catch::Approx(4.0f));

    // 损伤区域跟着过渡半径与偏移走。
    const Rect damage = list.damage();
    CHECK(damage.x == Catch::Approx(14.0f));
    CHECK(damage.y == Catch::Approx(16.0f));
    CHECK(damage.right() == Catch::Approx(70.0f));
    CHECK(damage.bottom() == Catch::Approx(72.0f));
}

TEST_CASE("Scene layers map onto instance spans", "[paint]") {
    jewel::render::SceneSnapshot scene;
    scene.viewport = {100.0f, 100.0f};

    jewel::render::ShapeItem first;
    first.shape = rectShape(Rect{0.0f, 0.0f, 50.0f, 50.0f});
    first.brush = white();
    scene.items.push_back(first);

    jewel::render::ShapeItem second = first;
    second.shape = rectShape(Rect{60.0f, 0.0f, 50.0f, 50.0f});
    scene.items.push_back(second);

    jewel::render::SceneLayer layer;
    layer.firstItem = 0;
    layer.itemCount = 1;
    layer.opacity = 0.5f;
    scene.layers.push_back(layer);

    const jewel::render::BuiltScene built = jewel::render::buildScene(scene);
    REQUIRE(built.layers.size() == 1);
    CHECK(built.layers[0].firstInstance == 0);
    CHECK(built.layers[0].instanceCount == 1);
    CHECK(built.layers[0].depth == 0);
    CHECK(built.layers[0].opacity == Catch::Approx(0.5f));
    // 组包围盒来自组内实例的形状包围盒；它含抗锯齿外扩，因此包住形状即可。
    CHECK(built.layers[0].bounds.x <= 0.0f);
    CHECK(built.layers[0].bounds.y <= 0.0f);
    CHECK(built.layers[0].bounds.right() >= 50.0f);
    CHECK(built.layers[0].bounds.bottom() >= 50.0f);
    CHECK(built.layers[0].bounds.width <= 56.0f);
    CHECK(built.layers[0].bounds.height <= 56.0f);

    // 两个形状的批次键相同，但图层边界必须切断批次。
    REQUIRE(built.batches.size() == 2);
    CHECK(built.batches[0].key.layer == 0);
    CHECK(built.batches[1].key.layer == jewel::render::kRootLayerSpan);
    CHECK(built.batches[0].instanceCount == 1);
    CHECK(built.batches[1].instanceCount == 1);
}

TEST_CASE("Widget blur wraps the subtree in a blur layer", "[paint]") {
    Dispatcher dispatcher;
    Ref<Border> card(new Border(dispatcher));
    card->background(white());
    card->blur(6.0f);
    jewel::detail::arrangeWidget(*card, Rect{0.0f, 0.0f, 80.0f, 80.0f});

    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(*card, options());
    REQUIRE(scene.layers.size() == 1);
    CHECK(scene.layers[0].blurRadius == Catch::Approx(6.0f));
    CHECK(scene.layers[0].backdropBlurRadius == Catch::Approx(0.0f));
    CHECK(scene.layers[0].opacity == Catch::Approx(1.0f));
    REQUIRE(scene.items.size() == 1);

    const jewel::render::BuiltScene built = jewel::render::buildScene(scene);
    REQUIRE(built.layers.size() == 1);
    CHECK(built.layers[0].blurRadius == Catch::Approx(6.0f));
    CHECK(built.layers[0].parent == jewel::render::kRootLayerSpan);
}

TEST_CASE("Brush layers compose alongside neighbouring content", "[paint]") {
    // 与示例页同构：渐变底 + 条纹 + 模糊画刷面板 + 亚克力面板，全部在同一个控件里。
    class BrushPage final : public Widget {
    public:
        explicit BrushPage(Dispatcher& dispatcher) : Widget(dispatcher) {}

        jewel::TypeId typeId() const noexcept override { return typeIdOf<BrushPage>(); }

    protected:
        Size measure(Size availableSize) override {
            (void)availableSize;
            return Size{200.0f, 200.0f};
        }

        void paint(PaintContext& context) override {
            context.drawShape(rectShape(Rect{0.0f, 0.0f, 200.0f, 200.0f}),
                              SolidBrush{Color{0.06f, 0.08f, 0.16f, 1.0f}});
            for (int index = 0; index < 4; ++index) {
                context.drawShape(
                    rectShape(Rect{20.0f + static_cast<float>(index) * 44.0f, 40.0f, 20.0f, 80.0f}),
                    white());
            }
            context.drawShape(
                rectShape(Rect{10.0f, 30.0f, 70.0f, 60.0f}, CornerRadii::uniform(14.0f)),
                BlurBrush{10.0f});
            AcrylicBrush acrylic;
            acrylic.tint = Color{0.1f, 0.2f, 0.3f, 0.7f};
            acrylic.blurRadius = 12.0f;
            context.drawShape(
                rectShape(Rect{120.0f, 30.0f, 70.0f, 60.0f}, CornerRadii::uniform(14.0f)), acrylic);
        }
    };

    Dispatcher dispatcher;
    Ref<BrushPage> page(new BrushPage(dispatcher));
    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(*page, options());

    REQUIRE(scene.layers.size() == 2);
    CHECK(scene.layers[0].backdropBlurRadius == Catch::Approx(10.0f));
    CHECK(scene.layers[0].clipShape.isEmpty() == false);
    CHECK(scene.layers[1].backdropBlurRadius == Catch::Approx(12.0f));
    // 亚克力在组内多一条 tint，模糊画刷没有。
    CHECK(scene.layers[0].itemCount == 0);
    CHECK(scene.layers[1].itemCount == 1);
    CHECK(scene.items.size() == 6);

    const jewel::render::BuiltScene built = jewel::render::buildScene(scene);
    REQUIRE(built.layers.size() == 2);
    CHECK(built.layers[0].clipMask == jewel::render::ClipMaskKind::Box);
    CHECK(built.layers[1].clipMask == jewel::render::ClipMaskKind::Box);
    CHECK(built.layers[0].parent == jewel::render::kRootLayerSpan);
    CHECK(built.layers[1].parent == jewel::render::kRootLayerSpan);
}

TEST_CASE("Blur brushes turn their shape into a backdrop layer", "[paint]") {    PaintContext context(Size{100.0f, 100.0f});
    const Shape panel = rectShape(Rect{20.0f, 20.0f, 60.0f, 40.0f}, CornerRadii::uniform(12.0f));
    context.drawShape(panel, BlurBrush{18.0f});

    const DisplayList list = context.finish();
    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(list, options());

    // `BlurBrush` 不产生普通填充条目：它变成一个没有自己内容的背景模糊组。
    CHECK(scene.items.empty());
    REQUIRE(scene.layers.size() == 1);
    CHECK(scene.layers[0].backdropBlurRadius == Catch::Approx(18.0f));
    CHECK(scene.layers[0].blurRadius == Catch::Approx(0.0f));
    CHECK(scene.layers[0].itemCount == 0);
    CHECK(scene.layers[0].opacity == Catch::Approx(1.0f));
    REQUIRE(scene.layers[0].clip.has_value());
    CHECK(*scene.layers[0].clip == (Rect{20.0f, 20.0f, 60.0f, 40.0f}));
    // 裁剪形状随图层一起传给合成器，用来遮住模糊扩散出圆角的部分。
    CHECK_FALSE(scene.layers[0].clipShape.isEmpty());

    const jewel::render::BuiltScene built = jewel::render::buildScene(scene);
    REQUIRE(built.layers.size() == 1);
    CHECK(built.layers[0].backdropBlurRadius == Catch::Approx(18.0f));
    CHECK(built.layers[0].clipMask == jewel::render::ClipMaskKind::Box);
    CHECK(built.layers[0].clipRadii.topLeft == Catch::Approx(12.0f));
}

TEST_CASE("Acrylic brushes add a tint inside the backdrop layer", "[paint]") {
    PaintContext context(Size{100.0f, 100.0f});
    AcrylicBrush acrylic;
    acrylic.tint = Color{0.1f, 0.2f, 0.3f, 0.72f};
    acrylic.blurRadius = 24.0f;
    acrylic.noiseOpacity = 0.08f;
    acrylic.luminosity = 0.25f;
    acrylic.saturation = 0.4f;
    acrylic.edge = EdgeMode::Mirror;
    context.drawShape(rectShape(Rect{10.0f, 10.0f, 80.0f, 60.0f}), acrylic);

    const DisplayList list = context.finish();
    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(list, options());

    REQUIRE(scene.layers.size() == 1);
    CHECK(scene.layers[0].backdropBlurRadius == Catch::Approx(24.0f));
    CHECK(scene.layers[0].noiseOpacity == Catch::Approx(0.08f));
    CHECK(scene.layers[0].luminosity == Catch::Approx(0.25f));
    CHECK(scene.layers[0].saturation == Catch::Approx(0.4f));
    CHECK(scene.layers[0].edge == EdgeMode::Mirror);
    REQUIRE(scene.items.size() == 1);
    REQUIRE(scene.items[0].brush.asSolid() != nullptr);
    CHECK(scene.items[0].brush.asSolid()->color.a == Catch::Approx(0.72f));
    CHECK(scene.items[0].brush.asSolid()->color.b == Catch::Approx(0.3f));
}

TEST_CASE("Elevation levels turn into theme shadows", "[paint]") {
    JEWEL_SKIP_UNLESS_MD3();
    Dispatcher dispatcher;
    Ref<Border> card(new Border(dispatcher));
    card->background(white());
    jewel::detail::arrangeWidget(*card, Rect{0.0f, 0.0f, 80.0f, 80.0f});

    SceneComposer composer;
    // Level0 没有阴影，只有一个填充条目。
    const jewel::render::SceneSnapshot flat = composer.build(*card, options());
    REQUIRE(flat.items.size() == 1);
    CHECK(flat.items[0].paint == jewel::render::ShapePaint::Fill);

    // MD3 Level2：模糊 3、偏移 2、alpha 0.16，阴影排在填充之前。
    card->elevation(jewel::style::ElevationLevel::Level2);
    const jewel::render::SceneSnapshot raised = composer.build(*card, options());
    REQUIRE(raised.items.size() == 2);
    CHECK(raised.items[0].paint == jewel::render::ShapePaint::Shadow);
    CHECK(raised.items[0].shadow.blurRadius == Catch::Approx(3.0f));
    CHECK(raised.items[0].shadow.offset.y == Catch::Approx(2.0f));
    CHECK(raised.items[0].shadow.color.a == Catch::Approx(0.16f).margin(0.01f));

    // 显式 `shadow()` 覆盖优先于层级。
    ShadowStyle overrideShadow;
    overrideShadow.color = Color{0.0f, 0.0f, 0.0f, 0.5f};
    overrideShadow.blurRadius = 20.0f;
    card->shadow(overrideShadow);
    const jewel::render::SceneSnapshot overridden = composer.build(*card, options());
    REQUIRE(overridden.items.size() == 2);
    CHECK(overridden.items[0].shadow.blurRadius == Catch::Approx(20.0f));
}

TEST_CASE("Control shadows reach the scene as shadow items", "[paint]") {
    Dispatcher dispatcher;
    Ref<Border> card(new Border(dispatcher));

    ShadowStyle shadow;
    shadow.color = Color{0.0f, 0.0f, 0.0f, 0.4f};
    shadow.blurRadius = 12.0f;
    shadow.offset = Point{0.0f, 2.0f};
    card->shadow(shadow);
    card->background(white());
    jewel::detail::arrangeWidget(*card, Rect{0.0f, 0.0f, 80.0f, 80.0f});

    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(*card, options());
    REQUIRE(scene.items.size() == 2);
    CHECK(scene.items[0].paint == jewel::render::ShapePaint::Shadow);
    CHECK(scene.items[0].shadow.blurRadius == Catch::Approx(12.0f));
    CHECK(scene.items[0].shadow.offset.y == Catch::Approx(2.0f));
    REQUIRE(scene.items[0].brush.asSolid() != nullptr);
    CHECK(scene.items[0].brush.asSolid()->color.a == Catch::Approx(0.4f));
    CHECK(scene.items[1].paint == jewel::render::ShapePaint::Fill);
}

TEST_CASE("Clips nest, intersect and stay balanced", "[paint]") {
    PaintContext context(Size{100.0f, 100.0f});
    context.pushClip(rectShape(Rect{0.0f, 0.0f, 50.0f, 50.0f}));
    CHECK(context.clipDepth() == 1);
    CHECK(context.clipBounds() == (Rect{0.0f, 0.0f, 50.0f, 50.0f}));

    context.pushClip(rectShape(Rect{25.0f, 25.0f, 50.0f, 50.0f}));
    CHECK(context.clipDepth() == 2);
    CHECK(context.clipBounds() == (Rect{25.0f, 25.0f, 25.0f, 25.0f}));

    context.drawShape(rectShape(Rect{0.0f, 0.0f, 100.0f, 100.0f}), white());
    context.popClip();
    CHECK(context.clipBounds() == (Rect{0.0f, 0.0f, 50.0f, 50.0f}));

    // 没有配对 `push` 的 `pop` 会被丢弃，而不是去展开栈。
    context.popLayer();
    CHECK(context.clipDepth() == 1);
    context.popClip();
    context.popClip();
    CHECK(context.clipDepth() == 0);

    const DisplayList list = context.finish();
    CHECK(list.maxClipDepth() == 2);
    // 绘制被裁剪到交集处，而不是外层裁剪区。
    CHECK(list.damage() == (Rect{25.0f, 25.0f, 25.0f, 25.0f}));
}

TEST_CASE("A paint that leaves blocks open is closed by finish", "[paint]") {
    PaintContext context(Size{10.0f, 10.0f});
    context.pushClip(rectShape(Rect{0.0f, 0.0f, 10.0f, 10.0f}));
    context.pushLayer(0.5f);
    context.drawShape(rectShape(Rect{0.0f, 0.0f, 10.0f, 10.0f}), white());

    const DisplayList list = context.finish();
    REQUIRE(list.size() == 5);
    CHECK(list[0].kind == PaintCommandKind::PushClip);
    CHECK(list[1].kind == PaintCommandKind::PushLayer);
    CHECK(list[2].kind == PaintCommandKind::Shape);
    CHECK(list[3].kind == PaintCommandKind::PopLayer);
    CHECK(list[4].kind == PaintCommandKind::PopClip);
    CHECK(list.maxClipDepth() == 1);
    CHECK(list.maxLayerDepth() == 1);
}

TEST_CASE("Theme changes refresh fixed-size recordings up to local overrides", "[paint]") {
    Dispatcher dispatcher;
    StackProbe root(dispatcher);
    Ref<StackProbe> branch(new StackProbe(dispatcher));
    Ref<PaintProbe> inherited(new PaintProbe(dispatcher, Size{30.0f, 30.0f}));
    Ref<PaintProbe> local(new PaintProbe(dispatcher, Size{30.0f, 30.0f}));
    branch->add(inherited).add(local);
    root.add(branch);
    const auto initial = root.theme();
    CHECK_FALSE(local->hasThemeOverride());
    CHECK(local->theme() == initial);
    local->theme(initial);
    CHECK(local->hasThemeOverride());
    jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, 100.0f, 100.0f});
    SceneComposer composer;
    composer.build(root, options());
    const auto localVersion = local->measureVersion();
    local->theme(initial);
    branch->theme(jewel::Theme::dark());
    CHECK(inherited->theme() == branch->theme());
    CHECK(local->theme() == initial);
    composer.build(root, options());
    CHECK(inherited->paintCalls == 2);
    CHECK(local->paintCalls == 1);
    CHECK(local->measureVersion() == localVersion);
}

TEST_CASE("Widget paint output is cached until its key changes", "[paint]") {
    Dispatcher dispatcher;
    StackProbe root(dispatcher);
    Ref<PaintProbe> probe(new PaintProbe(dispatcher, Size{40.0f, 30.0f}));
    root.add(probe);
    jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, 100.0f, 100.0f});

    SceneComposer composer;
    composer.build(root, options());
    CHECK(probe->paintCalls == 1);
    const DisplayListKey first = probe->ownDisplayList().key();
    CHECK(first.isValid());
    CHECK(probe->ownDisplayList().drawCount() == 1);

    // 重建帧会回放录制内容。
    composer.build(root, options());
    CHECK(probe->paintCalls == 1);

    // 仅合成器层面的变化不会重新录制，但会移动场景条目。
    probe->opacity(0.5f);
    const jewel::render::SceneSnapshot faded = composer.build(root, options());
    CHECK(probe->paintCalls == 1);
    CHECK(probe->ownDisplayList().key() == first);
    REQUIRE(faded.items.size() == 1);
    // 最外层的组不透明度由后端按组合成，条目本身保持 1。
    CHECK(faded.items[0].opacity == Catch::Approx(1.0f));

    // 绘制失效会重新录制，列表键随之跟随版本变化。
    probe->invalidatePaint();
    composer.build(root, options());
    CHECK(probe->paintCalls == 2);
    CHECK(probe->ownDisplayList().key() != first);

    // 新的槽位会改变绘制可能依赖的几何。
    jewel::detail::arrangeWidget(*probe, Rect{0.0f, 0.0f, 20.0f, 20.0f});
    probe->invalidateMeasure();
    composer.build(root, options());
    CHECK(probe->paintCalls == 3);
}

TEST_CASE("Paint order follows the tree and the z index", "[paint]") {
    Dispatcher dispatcher;
    Ref<StackProbe> root(new StackProbe(dispatcher));
    Ref<PaintProbe> low(new PaintProbe(dispatcher, Size{20.0f, 20.0f}));
    Ref<PaintProbe> high(new PaintProbe(dispatcher, Size{20.0f, 20.0f}));
    low->box(rectShape(Rect{0.0f, 0.0f, 20.0f, 20.0f}), red());
    high->box(rectShape(Rect{0.0f, 0.0f, 20.0f, 20.0f}), white());
    // 先声明的是 high，但由于 z 索引它最后绘制。
    high->zIndex(10);
    root->add(high);
    root->add(low);
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 100.0f, 100.0f});

    SceneComposer composer;
    jewel::render::SceneSnapshot scene = composer.build(*root, options());
    REQUIRE(scene.items.size() == 2);
    REQUIRE(scene.items[0].brush.asSolid() != nullptr);
    CHECK(scene.items[0].brush.asSolid()->color.r == Catch::Approx(1.0f));
    CHECK(scene.items[0].brush.asSolid()->color.g == Catch::Approx(0.0f));
    REQUIRE(scene.items[1].brush.asSolid() != nullptr);
    CHECK(scene.items[1].brush.asSolid()->color.g == Catch::Approx(1.0f));

    // 重新排序后两份录制都保留，改变的只是发射顺序。
    low->zIndex(20);
    scene = composer.build(*root, options());
    REQUIRE(scene.items.size() == 2);
    CHECK(scene.items[0].brush.asSolid()->color.g == Catch::Approx(1.0f));
    CHECK(scene.items[1].brush.asSolid()->color.g == Catch::Approx(0.0f));
    CHECK(low->paintCalls == 1);
    CHECK(high->paintCalls == 1);
}

TEST_CASE("Slot offsets and render transforms compose down the tree", "[paint]") {
    Dispatcher dispatcher;
    Ref<StackProbe> root(new StackProbe(dispatcher));
    Ref<PaintProbe> child(new PaintProbe(dispatcher, Size{20.0f, 10.0f}));
    root->add(child);
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 100.0f, 100.0f});
    jewel::detail::arrangeWidget(*child, Rect{10.0f, 20.0f, 20.0f, 10.0f});

    child->transform(Transform2D::translation({5.0f, 5.0f}));
    SceneComposer composer;
    jewel::render::SceneSnapshot scene = composer.build(*root, options());
    REQUIRE(scene.items.size() == 1);
    CHECK(scene.items[0].transform.dx == Catch::Approx(15.0f));
    CHECK(scene.items[0].transform.dy == Catch::Approx(25.0f));

    // 渲染变换围绕变换原点、相对槽位生效。
    child->transform(Transform2D::scale(2.0f, 2.0f));
    child->transformOrigin(jewel::TransformOrigin::center());
    scene = composer.build(*root, options());
    REQUIRE(scene.items.size() == 1);
    const Rect bounds = scene.items[0].transform.transformBounds(Rect{0.0f, 0.0f, 20.0f, 10.0f});
    CHECK(bounds == (Rect{0.0f, 15.0f, 40.0f, 20.0f}));
}

TEST_CASE("clipToBounds clips the whole subtree", "[paint]") {
    Dispatcher dispatcher;
    Ref<StackProbe> root(new StackProbe(dispatcher));
    Ref<PaintProbe> child(new PaintProbe(dispatcher, Size{80.0f, 80.0f}));
    root->add(child);
    root->clipToBounds(true);
    jewel::detail::arrangeWidget(*root, Rect{10.0f, 10.0f, 40.0f, 30.0f});
    jewel::detail::arrangeWidget(*child, Rect{0.0f, 0.0f, 80.0f, 80.0f});

    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(*root, options());
    REQUIRE(scene.items.size() == 1);
    REQUIRE(scene.items[0].clip.has_value());
    CHECK(*scene.items[0].clip == (Rect{10.0f, 10.0f, 40.0f, 30.0f}));
}

TEST_CASE("Group opacity becomes a layer and fades the items", "[paint]") {
    Dispatcher dispatcher;
    Ref<StackProbe> root(new StackProbe(dispatcher));
    Ref<StackProbe> group(new StackProbe(dispatcher));
    Ref<PaintProbe> leaf(new PaintProbe(dispatcher, Size{20.0f, 20.0f}));
    group->add(leaf);
    root->add(group);
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 100.0f, 100.0f});
    jewel::detail::arrangeWidget(*group, Rect{0.0f, 0.0f, 60.0f, 60.0f});

    root->opacity(0.5f);
    group->opacity(0.5f);

    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(*root, options());
    REQUIRE(scene.layers.size() == 2);
    CHECK(scene.layers[0].parent == jewel::render::SceneLayer::kRootLayer);
    CHECK(scene.layers[0].opacity == Catch::Approx(0.5f));
    CHECK(scene.layers[1].parent == 0);
    CHECK(scene.layers[1].opacity == Catch::Approx(0.5f));
    REQUIRE(scene.items.size() == 1);
    // 两层都由后端离屏合成：条目本身不再折进任何透明度。
    CHECK(scene.items[0].opacity == Catch::Approx(1.0f));
}

TEST_CASE("Images paint as an ordinary shape command", "[paint]") {
    const std::vector<std::uint8_t> pixels{255, 0, 0, 255};
    ImageBrush brush;
    brush.image = Bitmap::fromPixels(Size{1.0f, 1.0f}, pixels);
    REQUIRE_FALSE(brush.image.isEmpty());

    PaintContext context(Size{100.0f, 100.0f});
    // 图像没有专用绘制入口：它就是矩形形状 + 图像画刷。
    context.drawShape(rectShape(Rect{5.0f, 5.0f, 30.0f, 20.0f}), brush);
    const DisplayList list = context.finish();
    REQUIRE(list.size() == 1);
    CHECK(list[0].kind == PaintCommandKind::Shape);
    CHECK(list[0].shape.bounds() == (Rect{5.0f, 5.0f, 30.0f, 20.0f}));
    REQUIRE(list[0].brush.asImage() != nullptr);
    CHECK(list[0].brush.asImage()->image == brush.image);

    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(list, options());
    REQUIRE(scene.items.size() == 1);
    CHECK(scene.items[0].shape.bounds() == (Rect{5.0f, 5.0f, 30.0f, 20.0f}));
    CHECK(scene.items[0].brush.type() == jewel::BrushType::Image);
    CHECK(composer.stats().shapes == 1);
}

TEST_CASE("A solid fill directly followed by its border merges into one item", "[paint]") {
    const Shape box =
        rectShape(Rect{5.5f, 5.5f, 30.0f, 20.0f}, CornerRadii::uniform(6.0f));
    BorderStyle border;
    for (const BorderEdge edge :
         {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
        border.edge(edge).width = 1.0f;
        border.edge(edge).brush = red();
    }

    PaintContext context(Size{100.0f, 100.0f});
    context.drawShape(box, white());
    context.drawBorder(box, border);
    const DisplayList list = context.finish();
    REQUIRE(list.size() == 2);

    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(list, options());
    REQUIRE(scene.items.size() == 1);
    CHECK(scene.items[0].paint == jewel::render::ShapePaint::Border);
    REQUIRE(scene.items[0].brush.asSolid() != nullptr);
    CHECK(composer.stats().shapes == 1);
    CHECK(composer.stats().borders == 1);
}

TEST_CASE("Text commands rasterize into glyph runs", "[paint]") {
    const std::string path = testFontPath();
    if (path.empty()) {
        WARN("no system font available; skipping the text paint case");
        return;
    }
    const jewel::Result<jewel::FontFamily> family = jewel::FontFamily::fromFile(path);
    REQUIRE(family.hasValue());
    TextStyle style;
    style.font = jewel::Font::fromFamily(family.value(), 16.0f);
    const TextLayout layout = TextLayout::create("Jewel", style, 0.0f, 1.0f);
    REQUIRE_FALSE(layout.empty());

    Dispatcher dispatcher;
    Ref<StackProbe> root(new StackProbe(dispatcher));
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 100.0f, 100.0f});

    PaintContext context(Size{100.0f, 100.0f});
    context.pushClip(rectShape(Rect{0.0f, 0.0f, 50.0f, 50.0f}));
    context.drawText(layout, jewel::Point{2.0f, 3.0f}, white());
    context.popClip();
    const DisplayList list = context.finish();
    REQUIRE(list.size() == 3);
    CHECK(list[1].kind == PaintCommandKind::Text);
    CHECK(list[1].text.hash() == layout.hash());

    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(list, options());
    CHECK_FALSE(scene.glyphs.empty());
    CHECK(composer.stats().glyphs > 0);
    CHECK_FALSE(scene.atlasPages.empty());
    REQUIRE(scene.glyphs[0].clip.has_value());
    CHECK(*scene.glyphs[0].clip == (Rect{0.0f, 0.0f, 50.0f, 50.0f}));
}

TEST_CASE("Cached text subtrees track atlas versions without owning pixels", "[paint]") {
    const std::string path = testFontPath();
    if (path.empty()) {
        SKIP("no system font available");
    }
    const auto family = jewel::FontFamily::fromFile(path);
    REQUIRE(family.hasValue());
    TextStyle style;
    style.font = jewel::Font::fromFamily(family.value(), 16.0f);
    jewel::detail::GlyphCache cache;
    const auto runs = jewel::detail::buildTextRuns(
        TextLayout::create("Jewel", style, 0.0f, 1.0f), cache, {}, {});
    REQUIRE(runs.hasValue());
    REQUIRE(runs->glyphs > 0);
    REQUIRE(cache.pageCount() == 1);
    CHECK_FALSE(cache.atlas().pages().front().immutable);

    Dispatcher dispatcher;
    Ref<StackProbe> root(new StackProbe(dispatcher));
    Ref<jewel::TextBlock> label(new jewel::TextBlock(dispatcher));
    label->font(style.font);
    label->text("Jewel");
    root->add(label);
    jewel::detail::measureWidget(*root, Size{200.0f, 50.0f});
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 200.0f, 50.0f});
    SceneComposer composer(cache);
    std::weak_ptr<const std::vector<std::uint8_t>> oldPixels;
    {
        const auto first = composer.build(*root, options());
        REQUIRE(first.atlasPages.size() == 1);
        oldPixels = first.atlasPages.front().pixels;
        REQUIRE_FALSE(oldPixels.expired());
        cache.clear();
        CHECK_FALSE(oldPixels.expired());
    }
    CHECK(oldPixels.expired());
    const auto rebuilt = composer.build(*root, options());
    REQUIRE(rebuilt.atlasPages.size() == 1);
    REQUIRE_FALSE(rebuilt.glyphs.empty());
    // 只重录父节点；下一帧复用整个父片段时仍须提交子节点的图集页。
    root->invalidatePaint();
    const auto parent = composer.build(*root, options());
    REQUIRE(parent.atlasPages.size() == 1);
    const auto reused = composer.build(*root, options());
    REQUIRE(reused.atlasPages.size() == 1);
    CHECK(reused.atlasPages.front().pixels == rebuilt.atlasPages.front().pixels);
    CHECK(reused.glyphs.size() == rebuilt.glyphs.size());
}

TEST_CASE("Every glyph of a frame samples uploaded atlas pixels", "[paint]") {
    const std::string path = testFontPath();
    if (path.empty()) {
        WARN("no system font available; skipping the atlas coverage case");
        return;
    }
    const jewel::Result<jewel::FontFamily> family = jewel::FontFamily::fromFile(path);
    REQUIRE(family.hasValue());
    TextStyle style;
    style.font = jewel::Font::fromFamily(family.value(), 16.0f);

    // 两个布局，使第二个在第一个已转为场景数据之后才光栅化字形：
    // 图集快照必须在整趟遍历结束后再取。
    const TextLayout first = TextLayout::create("Jewel", style, 0.0f, 1.0f);
    const TextLayout second = TextLayout::create("Ui", style, 0.0f, 1.0f);
    REQUIRE_FALSE(first.empty());
    REQUIRE_FALSE(second.empty());

    Dispatcher dispatcher;
    Ref<StackProbe> root(new StackProbe(dispatcher));
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, 100.0f, 100.0f});

    PaintContext context(Size{100.0f, 100.0f});
    context.drawText(first, jewel::Point{2.0f, 4.0f}, white());
    context.drawText(second, jewel::Point{2.0f, 24.0f}, white());

    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(context.finish(), options());
    REQUIRE(scene.atlasPages.size() == 1);

    const jewel::render::AtlasPageSnapshot& page = scene.atlasPages[0];
    REQUIRE(page.pixels != nullptr);
    REQUIRE(page.format == jewel::GlyphFormat::Alpha8);

    std::size_t sampled = 0;
    for (const jewel::render::GlyphItem& run : scene.glyphs) {
        for (const jewel::render::GlyphQuad& quad : run.glyphs) {
            REQUIRE(page.layer == quad.layer);
            const auto x0 = static_cast<std::uint32_t>(quad.uv.x * static_cast<float>(page.width));
            const auto y0 = static_cast<std::uint32_t>(quad.uv.y * static_cast<float>(page.height));
            const auto x1 = x0 + static_cast<std::uint32_t>(
                                     quad.uv.width * static_cast<float>(page.width) + 0.5f);
            const auto y1 = y0 + static_cast<std::uint32_t>(
                                     quad.uv.height * static_cast<float>(page.height) + 0.5f);
            bool covered = false;
            for (std::uint32_t y = y0; y < y1 && !covered; ++y) {
                for (std::uint32_t x = x0; x < x1 && !covered; ++x) {
                    covered = (*page.pixels)[static_cast<std::size_t>(y) * page.width + x] != 0;
                }
            }
            INFO("quad at " << quad.transform.dx << ", " << quad.transform.dy);
            CHECK(covered);
            ++sampled;
        }
    }
    // 格式与裁剪相同，因此两段文本共用一个绘制段；关键在于第二个布局的
    // 字形也出现在上传的图集页中。
    CHECK(scene.glyphs.size() == 1);
    CHECK(sampled == composer.stats().glyphs);
    CHECK(sampled > 4);
}

TEST_CASE("A text change repaints even when the width stays the same", "[paint]") {
    const std::string path = testFontPath();
    if (path.empty()) {
        WARN("no system font available; skipping the text refresh case");
        return;
    }
    const jewel::Result<jewel::FontFamily> family = jewel::FontFamily::fromFile(path);
    REQUIRE(family.hasValue());

    // 拉伸到固定宽度：换字不改变布局宽度，只有缓存键包含文本才能注意到变化。
    Dispatcher dispatcher;
    Ref<jewel::TextBlock> block(new jewel::TextBlock(dispatcher));
    block->text("AAAA");
    block->font(jewel::Font::fromFamily(family.value(), 16.0f));
    jewel::detail::measureWidget(*block, Size{200.0f, 50.0f});
    jewel::detail::arrangeWidget(*block, Rect{0.0f, 0.0f, 200.0f, 50.0f});

    SceneComposer composer;
    const jewel::render::SceneSnapshot before = composer.build(*block, options());
    REQUIRE_FALSE(before.glyphs.empty());
    REQUIRE_FALSE(before.glyphs[0].glyphs.empty());
    const Rect firstUv = before.glyphs[0].glyphs[0].uv;

    block->text("BBBB");
    jewel::detail::measureWidget(*block, Size{200.0f, 50.0f});
    jewel::detail::arrangeWidget(*block, Rect{0.0f, 0.0f, 200.0f, 50.0f});
    const jewel::render::SceneSnapshot after = composer.build(*block, options());
    REQUIRE_FALSE(after.glyphs.empty());
    REQUIRE_FALSE(after.glyphs[0].glyphs.empty());
    // 换的是字，不是位置：图集里的字形必须跟着换。
    CHECK(after.glyphs[0].glyphs[0].uv != firstUv);
}

TEST_CASE("Text draws with the layout's own foreground brush", "[paint]") {
    const std::string path = testFontPath();
    if (path.empty()) {
        WARN("no system font available; skipping the style foreground case");
        return;
    }
    const jewel::Result<jewel::FontFamily> family = jewel::FontFamily::fromFile(path);
    REQUIRE(family.hasValue());
    TextStyle style;
    style.font = jewel::Font::fromFamily(family.value(), 16.0f);

    // 颜色由样式持有，因此没有前景色的布局什么也不绘制。
    const TextLayout plain = TextLayout::create("Jewel", style, 0.0f, 1.0f);
    REQUIRE_FALSE(plain.empty());
    CHECK(plain.foreground().isNone());
    PaintContext empty(Size{100.0f, 100.0f});
    empty.drawText(plain, jewel::Point{0.0f, 0.0f});
    empty.drawText(plain, jewel::Point{0.0f, 0.0f}, Brush::none());
    CHECK(empty.finish().size() == 0);

    style.foreground = Brush{SolidBrush{Color::fromHex(0x3366CC)}}.withOpacity(0.5f);
    const TextLayout styled = TextLayout::create("Jewel", style, 0.0f, 1.0f);
    REQUIRE_FALSE(styled.empty());
    // 几何负载与 `plain` 共享，而仅用于绘制的前景色属于每个布局值各自所有。
    CHECK(styled.hash() == plain.hash());
    CHECK(styled.foreground() == style.foreground);

    PaintContext context(Size{100.0f, 100.0f});
    context.drawText(styled, jewel::Point{4.0f, 5.0f});
    // 显式画刷优先于布局自身的前景色。
    context.drawText(styled, jewel::Point{4.0f, 30.0f}, white());
    const DisplayList list = context.finish();
    REQUIRE(list.size() == 2);
    CHECK(list[0].kind == PaintCommandKind::Text);
    CHECK(list[0].text.hash() == styled.hash());
    CHECK(list[0].origin == (jewel::Point{4.0f, 5.0f}));
    CHECK(list[0].brush == style.foreground);
    CHECK(list[1].brush == white());

    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(list, options());
    REQUIRE_FALSE(scene.glyphs.empty());
    REQUIRE_FALSE(scene.glyphs[0].glyphs.empty());
    // 合成器把画刷不透明度折算进字形颜色。
    CHECK(scene.glyphs[0].glyphs[0].color.a == Catch::Approx(0.5f));
}

TEST_CASE("Scene snapshots carry the target description and damage", "[paint]") {
    PaintContext context(Size{100.0f, 80.0f}, 2.0f);
    context.drawShape(rectShape(Rect{10.0f, 10.0f, 20.0f, 20.0f}), white());
    const DisplayList list = context.finish();

    SceneBuildOptions build;
    build.viewport = {100.0f, 80.0f};
    build.dpiScale = 2.0f;
    build.epoch = 7;
    build.clearColor = jewel::render::ClearColor{0.1f, 0.2f, 0.3f, 1.0f};

    SceneComposer composer;
    const jewel::render::SceneSnapshot full = composer.build(list, build);
    CHECK(full.viewport == (Size{100.0f, 80.0f}));
    CHECK(full.layoutSize == (Size{100.0f, 80.0f}));
    CHECK(full.dpiScale == Catch::Approx(2.0f));
    CHECK(full.epoch == 7);
    CHECK(full.clearColor.r == Catch::Approx(0.1f));
    CHECK(full.damage.entireTarget);
    CHECK(full.damage.bounds == (Rect{0.0f, 0.0f, 100.0f, 80.0f}));

    build.incrementalDamage = true;
    const jewel::render::SceneSnapshot incremental = composer.build(list, build);
    CHECK_FALSE(incremental.damage.entireTarget);
    REQUIRE(incremental.damage.rects.size() == 1);
    CHECK(incremental.damage.bounds == (Rect{10.0f, 10.0f, 20.0f, 20.0f}));
}

TEST_CASE("Layer nesting is capped at eight groups", "[paint]") {
    PaintContext context(Size{10.0f, 10.0f});
    for (int index = 0; index < 10; ++index) {
        context.pushLayer(0.9f);
    }
    context.drawShape(rectShape(Rect{0.0f, 0.0f, 10.0f, 10.0f}), white());
    for (int index = 0; index < 10; ++index) {
        context.popLayer();
    }
    const DisplayList list = context.finish();
    CHECK(list.maxLayerDepth() == 10);

    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(list, options());
    // 深度上限内的组各自离屏合成，第 9、10 层被拒绝，它们的透明度折进条目。
    CHECK(scene.layers.size() == 8);
    REQUIRE(scene.items.size() == 1);
    CHECK(scene.items[0].opacity == Catch::Approx(0.9f * 0.9f).epsilon(1e-4));
}

TEST_CASE("Display lists are immutable values", "[paint]") {
    PaintContext context(Size{10.0f, 10.0f});
    context.drawShape(rectShape(Rect{0.0f, 0.0f, 10.0f, 10.0f}), white());
    const DisplayList list = context.finish();
    const DisplayList copy = list;

    CHECK(copy.size() == 1);
    CHECK(copy.damage() == list.damage());
    CHECK(copy[0].kind == PaintCommandKind::Shape);

    const DisplayList empty;
    CHECK(empty.empty());
    CHECK(empty.size() == 0);
    CHECK(empty.drawCount() == 0);
    CHECK(empty.damage() == Rect{});
    CHECK_FALSE(empty.key().isValid());
}
