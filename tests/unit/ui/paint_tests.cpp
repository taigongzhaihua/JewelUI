#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/text/font.hpp>
#include <jewel/text/font_family.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/text/text_style.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>
#include <filesystem>
#include <string>
#include <vector>

#include "support/test_font.hpp"
#include "support/ui_probes.hpp"
#include "ui/scene_builder.hpp"

using jewel::Bitmap;
using jewel::BoxShape;
using jewel::Brush;
using jewel::Color;
using jewel::Dispatcher;
using jewel::DisplayList;
using jewel::DisplayListKey;
using jewel::ImageBrush;
using jewel::PaintCommand;
using jewel::PaintCommandKind;
using jewel::PaintContext;
using jewel::Rect;
using jewel::rectShape;
using jewel::Ref;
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

    // Damage covers both rectangles; the stroke adds half its width around its box.
    const Rect damage = list.damage();
    CHECK(damage.x == Catch::Approx(10.0f));
    CHECK(damage.y == Catch::Approx(9.0f));
    CHECK(damage.right() == Catch::Approx(61.0f));
    CHECK(damage.bottom() == Catch::Approx(31.0f));

    // finish() hands the recording over and leaves the context empty.
    CHECK(context.finish().empty());
    CHECK(context.clipDepth() == 0);
    CHECK(context.layerDepth() == 0);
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

    // A pop without a matching push is dropped instead of unwinding the stack.
    context.popLayer();
    CHECK(context.clipDepth() == 1);
    context.popClip();
    context.popClip();
    CHECK(context.clipDepth() == 0);

    const DisplayList list = context.finish();
    CHECK(list.maxClipDepth() == 2);
    // The drawing is clipped to the intersection, not to the outer clip.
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

    // Rebuilding the frame replays the recording.
    composer.build(root, options());
    CHECK(probe->paintCalls == 1);

    // Compositor-only changes do not re-record, but move the scene items.
    probe->opacity(0.5f);
    const jewel::render::SceneSnapshot faded = composer.build(root, options());
    CHECK(probe->paintCalls == 1);
    CHECK(probe->ownDisplayList().key() == first);
    REQUIRE(faded.items.size() == 1);
    CHECK(faded.items[0].opacity == Catch::Approx(0.5f));

    // A paint invalidation re-records, and the list key follows the version.
    probe->invalidatePaint();
    composer.build(root, options());
    CHECK(probe->paintCalls == 2);
    CHECK(probe->ownDisplayList().key() != first);

    // A new slot changes the geometry a paint can depend on.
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
    // Declared high first, painted last because of its z index.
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

    // Reordering keeps both recordings alive, only the emission order changes.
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

    // The render transform runs about the transform origin, relative to the slot.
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
    // Until the backend composites layers, the product lands on the item.
    CHECK(scene.items[0].opacity == Catch::Approx(0.25f));
}

TEST_CASE("Images become rectangle items that keep their brush", "[paint]") {
    const std::vector<std::uint8_t> pixels{255, 0, 0, 255};
    ImageBrush brush;
    brush.image = Bitmap::fromPixels(Size{1.0f, 1.0f}, pixels);
    REQUIRE_FALSE(brush.image.isEmpty());

    PaintContext context(Size{100.0f, 100.0f});
    context.drawImage(brush, Rect{5.0f, 5.0f, 30.0f, 20.0f});
    const DisplayList list = context.finish();
    REQUIRE(list.size() == 1);
    CHECK(list[0].kind == PaintCommandKind::Image);
    CHECK(list[0].image.image == brush.image);

    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(list, options());
    REQUIRE(scene.items.size() == 1);
    CHECK(scene.items[0].shape.bounds() == (Rect{5.0f, 5.0f, 30.0f, 20.0f}));
    CHECK(scene.items[0].brush.type() == jewel::BrushType::Image);
    CHECK(composer.stats().images == 1);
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

    // Two layouts, so the second one rasterizes glyphs after the first has been turned
    // into scene data: the atlas snapshot has to be taken once the walk is done.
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
    // Same format and clip, so both texts share one run; what matters is that the second
    // layout's glyphs are in the uploaded page too.
    CHECK(scene.glyphs.size() == 1);
    CHECK(sampled == composer.stats().glyphs);
    CHECK(sampled > 4);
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

    // The style owns the tint, so a layout without one paints nothing.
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
    // The geometry payload is shared with `plain`, but the paint-only foreground is
    // per layout value.
    CHECK(styled.hash() == plain.hash());
    CHECK(styled.foreground() == style.foreground);

    PaintContext context(Size{100.0f, 100.0f});
    context.drawText(styled, jewel::Point{4.0f, 5.0f});
    // An explicit brush wins over the layout's foreground.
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
    // The composer folds brush opacity into the glyph colour.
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
    // Deeper groups are flattened into their parent instead of exceeding the budget.
    CHECK(scene.layers.size() == 8);
    REQUIRE(scene.items.size() == 1);
    CHECK(scene.items[0].opacity == Catch::Approx(std::pow(0.9f, 10.0f)).epsilon(1e-4));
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
