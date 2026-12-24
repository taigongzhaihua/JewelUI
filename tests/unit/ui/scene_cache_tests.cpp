// 场景片段缓存的等价性检查：缓存命中时拼进来的是上一帧的条目，因此"增量构建"与
// "全新构建"必须产出同一份场景。每个用例都拿一个从未构建过的合成器当预言机。

#include <jewel/core/binding.hpp>
#include <jewel/core/property.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/text/font.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/text/text_style.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>
#include <jewel/ui/properties.hpp>

#include <catch_amalgamated.hpp>
#include <cmath>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "support/test_font.hpp"
#include "ui/reconciler.hpp"
#include "ui/render_service.hpp"
#include "ui/scene_builder.hpp"
#include "ui/widget_internal.hpp"

namespace {

using jewel::Brush;
using jewel::Color;
using jewel::CornerRadii;
using jewel::Dispatcher;
using jewel::Rect;
using jewel::Ref;
using jewel::Size;
using jewel::SolidBrush;
using jewel::TextLayout;
using jewel::TextStyle;
using jewel::Transform2D;
using jewel::Widget;
using jewel::detail::SceneBuildOptions;
using jewel::detail::SceneComposer;

constexpr Size kViewport{640.0f, 480.0f};

SceneBuildOptions options() {
    SceneBuildOptions value;
    value.viewport = kViewport;
    value.dpiScale = 1.0f;
    return value;
}

// 文本样式必须带前景色：空画刷等于"继承主题"，而布局自身也没有画刷时就不会画。
jewel::TextStyle textStyle() {
    jewel::TextStyle style;
    style.font = jewel::Font::systemUI(14.0f);
    style.foreground = SolidBrush{Color::fromHex(0xFF000000)};
    return style;
}

// 场景的可比较指纹：条目几何、画刷、变换与裁剪，加上字形 run 与图层数量。
std::string signature(const jewel::render::SceneSnapshot& scene) {
    std::ostringstream out;
    out << "items=" << scene.items.size() << " layers=" << scene.layers.size()
        << " runs=" << scene.glyphs.size() << " pages=" << scene.atlasPages.size();
    for (const jewel::render::ShapeItem& item : scene.items) {
        const Rect bounds = item.shape.bounds();
        out << "\n  item paint=" << static_cast<int>(item.paint) << " opacity=" << item.opacity
            << " brush=" << item.brush.hash() << " bounds=" << bounds.x << "," << bounds.y << ","
            << bounds.width << "," << bounds.height << " transform=" << item.transform.m11 << ","
            << item.transform.m12 << "," << item.transform.m21 << "," << item.transform.m22 << ","
            << item.transform.dx << "," << item.transform.dy;
        if (item.clip.has_value()) {
            out << " clip=" << item.clip->x << "," << item.clip->y << "," << item.clip->width << ","
                << item.clip->height;
        }
    }
    for (const jewel::render::GlyphItem& run : scene.glyphs) {
        out << "\n  run glyphs=" << run.glyphs.size() << " format=" << static_cast<int>(run.format);
        if (run.clip.has_value()) {
            out << " clip=" << run.clip->x << "," << run.clip->y << "," << run.clip->width << ","
                << run.clip->height;
        }
        for (const jewel::render::GlyphQuad& quad : run.glyphs) {
            out << " " << std::lround(quad.transform.dx) << ":" << std::lround(quad.transform.dy)
                << "@" << std::lround(quad.color.r * 255.0f);
        }
    }
    for (const jewel::render::SceneLayer& layer : scene.layers) {
        out << "\n  layer opacity=" << layer.opacity << " items=" << layer.firstItem << "+"
            << layer.itemCount;
    }
    return out.str();
}

// 会画一个矩形并可按需改色的探针，用来模拟"重绘但没有改布局"。
class Box : public Widget {
public:
    Box(Dispatcher& dispatcher, Size content, Brush brush)
        : Widget(dispatcher), content_(content), brush_(std::move(brush)) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<Box>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    void recolor(Brush brush) {
        brush_ = std::move(brush);
        invalidatePaint();
    }

protected:
    Size measure(Size availableSize) override {
        (void)availableSize;
        return content_;
    }

    void paint(jewel::PaintContext& context) override {
        context.drawShape(rectShape(Rect{0.0f, 0.0f, content_.width, content_.height},
                                    CornerRadii::uniform(6.0f)),
                          brush_);
    }

private:
    Size content_;
    Brush brush_;
};

// 画一段文本的探针：字形 run 也必须能整段复用。
class Label : public Widget {
public:
    Label(Dispatcher& dispatcher, std::string text, TextStyle style)
        : Widget(dispatcher), text_(std::move(text)), style_(std::move(style)) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<Label>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    void setText(std::string text) {
        text_ = std::move(text);
        dirty_ = true;
        invalidatePaint();
    }

    // 上一帧生成的布局，供本帧的绘制使用。
    const TextLayout& layout() {
        if (dirty_) {
            layout_ = TextLayout::create(text_, style_, 320.0f, 1.0f);
            dirty_ = false;
        }
        return layout_;
    }

protected:
    Size measure(Size availableSize) override {
        (void)availableSize;
        const TextLayout& value = layout();
        return Size{value.width(), value.height()};
    }

    void paint(jewel::PaintContext& context) override {
        context.drawText(layout(), jewel::Point{0.0f, 0.0f}, style_.foreground);
    }

private:
    std::string text_;
    TextStyle style_;
    TextLayout layout_;
    bool dirty_ = true;
};

// 单列容器：卡片与标签各占一行。
class Column : public Widget {
public:
    explicit Column(Dispatcher& dispatcher) : Widget(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<Column>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    void add(Ref<Widget> child) {
        std::vector<Ref<Widget>> next(children().begin(), children().end());
        next.push_back(std::move(child));
        setChildren(std::move(next));
        invalidateMeasure();
    }

    void removeLast() {
        if (children().empty()) {
            return;
        }
        std::vector<Ref<Widget>> next(children().begin(), children().end() - 1);
        setChildren(std::move(next));
        invalidateMeasure();
    }

protected:
    Size measure(Size availableSize) override {
        float width = 0.0f;
        float height = 0.0f;
        for (const Ref<Widget>& child : children()) {
            const Size childSize = jewel::detail::measureWidget(*child, availableSize);
            width = std::max(width, childSize.width);
            height += childSize.height;
        }
        return Size{width, height};
    }

    void arrange(Rect finalRect) override {
        float y = finalRect.y;
        for (const Ref<Widget>& child : children()) {
            const float height = child->desiredSize().height;
            jewel::detail::arrangeWidget(*child, Rect{finalRect.x, y, finalRect.width, height});
            y += height;
        }
    }
};

// 一棵同时含形状与文本的树。
struct Tree {
    explicit Tree(Dispatcher& dispatcher, const TextStyle& style) : root(new Column(dispatcher)) {
        for (int index = 0; index < 6; ++index) {
            Ref<Box> box(
                new Box(dispatcher, Size{200.0f, 30.0f}, SolidBrush{Color::fromHex(0xFF6750A4)}));
            boxes.push_back(box);
            root->add(Ref<Widget>(box));
        }
        label = Ref<Label>(new Label(dispatcher, "JewelUI 场景缓存", style));
        root->add(Ref<Widget>(label));
    }

    Ref<Column> root;
    std::vector<Ref<Box>> boxes;
    Ref<Label> label;
};

void layoutTree(Tree& tree) {
    jewel::detail::measureWidget(*tree.root, kViewport);
    jewel::detail::arrangeWidget(*tree.root, Rect{0.0f, 0.0f, kViewport.width, kViewport.height});
}

// 同一个控件的显示列表里先画容器、再画文字：片段缓存要连同字形绘制位置一起复用。
class Tag : public Widget {
public:
    Tag(Dispatcher& dispatcher, const TextStyle& style) : Widget(dispatcher), style_(style) {
        layout_ = TextLayout::create("标签", style, 120.0f, 1.0f);
    }

    static jewel::TypeId typeTag() noexcept { return typeIdOf<Tag>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

protected:
    Size measure(Size) override { return Size{120.0f, 30.0f}; }

    void paint(jewel::PaintContext& context) override {
        context.drawShape(rectShape(Rect{0.0f, 0.0f, 120.0f, 30.0f}),
                          SolidBrush{Color::fromHex(0xFFE8DEF8)});
        context.drawText(layout_, jewel::Point{4.0f, 4.0f}, style_.foreground);
    }

private:
    TextStyle style_;
    TextLayout layout_;
};

// 带矩形裁剪的容器：可独立改尺寸和子节点偏移，用来覆盖“平移 + 裁剪变化”的片段复用。
class ClipHost : public Widget {
public:
    explicit ClipHost(Dispatcher& dispatcher) : Widget(dispatcher) {
        clipToBounds(true);
        horizontalAlignment(jewel::HorizontalAlignment::Left);
    }

    static jewel::TypeId typeTag() noexcept { return typeIdOf<ClipHost>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    void add(Ref<Widget> child) {
        std::vector<Ref<Widget>> next(children().begin(), children().end());
        next.push_back(std::move(child));
        setChildren(std::move(next));
        invalidateMeasure();
    }

    void update(float width, float offsetX) {
        width_ = width;
        offsetX_ = offsetX;
        invalidateMeasure();
    }

protected:
    Size measure(Size availableSize) override {
        (void)availableSize;
        float height = 0.0f;
        for (const Ref<Widget>& child : children()) {
            height += jewel::detail::measureWidget(*child, Size{width_, 1000.0f}).height;
        }
        return Size{width_, height};
    }

    void arrange(Rect finalRect) override {
        (void)finalRect;
        float y = 0.0f;
        for (const Ref<Widget>& child : children()) {
            const float height = child->desiredSize().height;
            jewel::detail::arrangeWidget(
                *child, Rect{offsetX_, y, width_, height});
            y += height;
        }
    }

private:
    float width_ = 240.0f;
    float offsetX_ = 10.0f;
};

void drawMarker(jewel::PaintContext& context, const Widget&, const float& width) {
    context.drawShape(rectShape(Rect{0, 0, width, 10}), SolidBrush{Color::fromHex(0xFFFFFFFF)});
}

} // namespace

TEST_CASE("Decorations follow children and own overlay in stable attachment order", "[scenecache]") {
    static int calls;
    calls = 0;
    struct Host final : Column {
        using Column::Column;
        bool paintsOverChildren() const override { return true; }
        void paintOverChildren(jewel::PaintContext& context) override {
            context.drawShape(rectShape(Rect{0, 0, 20, 10}), SolidBrush{Color::fromHex(0xFFFFFFFF)});
        }
        static void marker(jewel::PaintContext& context, const Widget& widget, const float& width) {
            ++calls;
            drawMarker(context, widget, width);
            context.pushClip(Rect{0, 0, 1, 1});
        }
    };
    static const jewel::DecorationProperty<float> first{"Test.First", 30.0f, Host::marker};
    static const jewel::DecorationProperty<float> second{"Test.Second", 40.0f, Host::marker};
    Dispatcher dispatcher;
    Host root(dispatcher);
    root.add(Ref<Widget>(new Box(dispatcher, Size{10, 10}, SolidBrush{Color::fromHex(0xFFFFFFFF)})));
    jewel::detail::measureWidget(root, kViewport);
    jewel::detail::arrangeWidget(root, Rect{0, 0, 100, 50});
    const auto measure = root.measureVersion();
    SceneComposer composer;
    const auto widths = [&] {
        std::vector<float> result;
        const auto scene = composer.build(root, options());
        for (const auto& item : scene.items) {
            CHECK_FALSE(item.clip.has_value());
            result.push_back(item.shape.bounds().width);
        }
        return result;
    };
    root.setProperty(first, 30.0f).setProperty(second, 40.0f);
    CHECK(widths() == std::vector<float>{10, 20, 30, 40});
    root.setProperty(first, 30.0f);
    CHECK(widths() == std::vector<float>{10, 20, 30, 40});
    CHECK(calls == 2);
    root.setProperty(first, 35.0f);
    CHECK(widths() == std::vector<float>{10, 20, 35, 40});
    root.clearAttached(first).setProperty(first, 25.0f);
    CHECK(widths() == std::vector<float>{10, 20, 40, 25});
    root.clearAttached(first).clearAttached(second);
    CHECK(widths() == std::vector<float>{10, 20});
    CHECK(root.measureVersion() == measure);
}

TEST_CASE("Bound decoration removal clears the cached foreground and subscription", "[scenecache]") {
    static const jewel::DecorationProperty<float> marker{"Test.Marker", 0.0f, drawMarker};
    Dispatcher dispatcher;
    jewel::detail::Reconciler reconciler;
    jewel::Property<float> width{12.0f};
    const jewel::Element plain = jewel::Stack();
    auto root = reconciler.mount(plain | marker << jewel::bind(width), dispatcher);
    REQUIRE(root);
    jewel::detail::measureWidget(*root, kViewport);
    jewel::detail::arrangeWidget(*root, Rect{0, 0, 100, 50});
    SceneComposer composer;
    const auto initial = composer.build(*root, options());
    REQUIRE(initial.items.size() == 1);
    CHECK(initial.items[0].shape.bounds().width == 12.0f);
    width.set(24.0f);
    const auto changed = composer.build(*root, options());
    REQUIRE(changed.items.size() == 1);
    CHECK(changed.items[0].shape.bounds().width == 24.0f);
    reconciler.reconcile(plain, *root);
    width.set(48.0f);
    CHECK_FALSE(root->hasAttached(marker));
    CHECK(composer.build(*root, options()).items.empty());
}

TEST_CASE("Parent reuse shares leaf shapes and glyphs across a sibling repaint", "[scenecache]") {
    Dispatcher dispatcher;
    Tree tree(dispatcher, textStyle());
    layoutTree(tree);
    SceneComposer composer;
    const auto first = composer.build(*tree.root, options());
    const auto original = signature(first);
    const auto reused = composer.build(*tree.root, options());
    REQUIRE(first.items.size() == tree.boxes.size());
    REQUIRE_FALSE(first.glyphs.empty());
    REQUIRE(signature(reused) == original);
    CHECK(&first.items[0] == &reused.items[0]);
    CHECK(&first.glyphs[0] == &reused.glyphs[0]);
    tree.boxes[2]->recolor(SolidBrush{Color::fromHex(0xFFFF0000)});
    const auto changed = composer.build(*tree.root, options());
    REQUIRE(changed.items.size() == first.items.size());
    REQUIRE(changed.glyphs.size() == first.glyphs.size());
    CHECK(&changed.items[0] == &first.items[0]);
    CHECK(&changed.items[2] != &first.items[2]);
    CHECK(&changed.glyphs[0] == &first.glyphs[0]);
    CHECK(signature(first) == original);
}

TEST_CASE("A cached scene matches a fresh build after a repaint", "[scenecache]") {
    Dispatcher dispatcher;
    Tree tree(dispatcher, textStyle());
    layoutTree(tree);

    SceneComposer incremental;
    REQUIRE_FALSE(incremental.build(*tree.root, options()).items.empty());

    // 改一行的颜色：布局不变，只有这一个控件的显示列表过期。
    tree.boxes[2]->recolor(SolidBrush{Color::fromHex(0xFFFF0000)});
    const jewel::render::SceneSnapshot cached = incremental.build(*tree.root, options());

    SceneComposer fresh;
    const jewel::render::SceneSnapshot expected = fresh.build(*tree.root, options());

    CHECK(signature(cached) == signature(expected));
}

TEST_CASE("A cached scene follows layout and structure changes", "[scenecache]") {
    Dispatcher dispatcher;
    Tree tree(dispatcher, textStyle());
    layoutTree(tree);

    SceneComposer incremental;
    REQUIRE_FALSE(incremental.build(*tree.root, options()).items.empty());

    // 换一个更窄的视口：所有槽位都会移动。
    jewel::detail::measureWidget(*tree.root, Size{320.0f, 480.0f});
    jewel::detail::arrangeWidget(*tree.root, Rect{0.0f, 0.0f, 320.0f, 480.0f});
    const jewel::render::SceneSnapshot moved = incremental.build(*tree.root, options());
    {
        SceneComposer fresh;
        CHECK(signature(moved) == signature(fresh.build(*tree.root, options())));
    }

    // 再加一个控件、再删一个控件。
    tree.root->add(Ref<Widget>(
        new Box(dispatcher, Size{120.0f, 20.0f}, SolidBrush{Color::fromHex(0xFF00FF00)})));
    layoutTree(tree);
    const jewel::render::SceneSnapshot added = incremental.build(*tree.root, options());
    {
        SceneComposer fresh;
        CHECK(signature(added) == signature(fresh.build(*tree.root, options())));
    }

    tree.root->removeLast();
    layoutTree(tree);
    const jewel::render::SceneSnapshot removed = incremental.build(*tree.root, options());
    {
        SceneComposer fresh;
        CHECK(signature(removed) == signature(fresh.build(*tree.root, options())));
    }
}

TEST_CASE("A cached scene follows text and group opacity changes", "[scenecache]") {
    if (jewel::test::testFontPath().empty()) {
        WARN("the test font is missing; skipping");
        return;
    }
    Dispatcher dispatcher;
    Tree tree(dispatcher, textStyle());
    layoutTree(tree);

    SceneComposer incremental;
    const jewel::render::SceneSnapshot initial = incremental.build(*tree.root, options());
    REQUIRE_FALSE(initial.items.empty());
    // 文本必须真的进了场景，否则这个用例没有覆盖字形 run 的复用。
    REQUIRE_FALSE(initial.glyphs.empty());
    tree.label->setText("改过的文本");
    layoutTree(tree);
    const jewel::render::SceneSnapshot retitled = incremental.build(*tree.root, options());
    {
        SceneComposer fresh;
        CHECK(signature(retitled) == signature(fresh.build(*tree.root, options())));
    }

    // 组不透明度把子树放进离屏组：这一段不能整段拼接。
    tree.boxes[1]->setProperty(Widget::OpacityProperty, 0.5f);
    const jewel::render::SceneSnapshot faded = incremental.build(*tree.root, options());
    {
        SceneComposer fresh;
        CHECK(signature(faded) == signature(fresh.build(*tree.root, options())));
    }

    // 转一个控件：环境里的变换变了，缓存必须失效。
    tree.boxes[3]->setProperty(Widget::TransformProperty, Transform2D::rotation(0.25f));
    const jewel::render::SceneSnapshot rotated = incremental.build(*tree.root, options());
    {
        SceneComposer fresh;
        CHECK(signature(rotated) == signature(fresh.build(*tree.root, options())));
    }
}

TEST_CASE("A cached scene matches a fresh build under a clipping ancestor", "[scenecache]") {
    Dispatcher dispatcher;
    Tree tree(dispatcher, textStyle());
    tree.root->setProperty(Widget::ClipToBoundsProperty, true);
    layoutTree(tree);

    SceneComposer incremental;
    REQUIRE_FALSE(incremental.build(*tree.root, options()).items.empty());
    tree.boxes[4]->recolor(SolidBrush{Color::fromHex(0xFF0000FF)});
    const jewel::render::SceneSnapshot cached = incremental.build(*tree.root, options());

    SceneComposer fresh;
    CHECK(signature(cached) == signature(fresh.build(*tree.root, options())));
}

TEST_CASE("Presentation and failure recovery are local to a surface", "[scenecache]") {
    jewel::render::SceneSnapshot scene;
    scene.viewport = kViewport;
    scene.damage.entireTarget = false;
    scene.damage.add({10.0f, 20.0f, 30.0f, 40.0f});
    jewel::detail::SurfaceFrame first;
    jewel::detail::SurfaceFrame second;
    for (auto* frame : {&first, &second}) {
        frame->accept(scene);
        CHECK(frame->prepare(scene.clearColor, kViewport, 1.0f).damage.entireTarget);
        frame->finish(true);
    }
    first.accept(scene);
    REQUIRE(first.pending);
    CHECK_FALSE(second.pending);
    const auto partial = first.prepare(scene.clearColor, kViewport, 1.0f);
    CHECK_FALSE(partial.damage.entireTarget);
    CHECK(partial.damage.bounds == (Rect{9.0f, 19.0f, 32.0f, 42.0f}));
    CHECK(first.prepare(scene.clearColor, kViewport, 2.0f).damage.entireTarget);
    CHECK(first.prepare(scene.clearColor, Size{400.0f, 300.0f}, 1.0f).damage.entireTarget);
    first.finish(false);
    first.accept(scene);
    CHECK(first.prepare(scene.clearColor, kViewport, 1.0f).damage.entireTarget);
    first.finish(true);
    second.invalidate();
    CHECK_FALSE(first.pending);
    CHECK(second.pending);
    CHECK(second.prepare(scene.clearColor, kViewport, 1.0f).damage.entireTarget);

    auto blurred = scene;
    blurred.layers.emplace_back().blurRadius = 5.0f;
    first.accept(std::move(blurred));
    first.finish(true);
    first.accept(scene);
    CHECK(first.prepare(scene.clearColor, kViewport, 1.0f).damage.entireTarget);
}

TEST_CASE("Repeated dropped frames retain bounds-only damage", "[scenecache]") {
    jewel::render::SceneSnapshot pending;
    pending.damage.entireTarget = false;
    pending.damage.bounds = {5.0f, 5.0f, 10.0f, 10.0f};
    for (int i = 1; i <= 20; ++i) {
        jewel::render::SceneSnapshot next;
        next.damage.entireTarget = false;
        next.damage.add({20.0f * i, 5.0f, 10.0f, 10.0f});
        jewel::detail::coalesceScene(pending, std::move(next));
    }
    CHECK_FALSE(pending.damage.entireTarget);
    CHECK(pending.damage.bounds == (Rect{5.0f, 5.0f, 405.0f, 10.0f}));
    CHECK(pending.damage.rects.size() <= 2);
}

TEST_CASE("Coalescing preserves full damage and changes of coordinate system", "[scenecache]") {
    jewel::render::SceneSnapshot pending;
    pending.viewport = kViewport;
    pending.damage.entireTarget = false;
    auto next = pending;
    SECTION("whole frame") { pending.damage.clear(); }
    SECTION("background") { next.clearColor.r = 0.9f; }
    SECTION("DPI") { next.dpiScale = 1.5f; }
    SECTION("epoch") { ++next.epoch; }
    SECTION("resize") { next.viewport.width += 10.0f; }
    jewel::detail::coalesceScene(pending, next);
    CHECK(pending.damage.entireTarget);
    CHECK(pending.viewport == next.viewport);
    CHECK(pending.clearColor == next.clearColor);
}

TEST_CASE("Uncached large trees clear removed content and hidden roots", "[scenecache]") {
    Dispatcher dispatcher;
    Column root(dispatcher);
    for (int i = 0; i < 130; ++i) {
        root.add(Ref<Widget>(new Box(dispatcher, Size{10.0f, 2.0f},
                                     SolidBrush{Color::fromHex(0xFF6750A4)})));
    }
    SceneComposer composer;
    auto config = options();
    config.incrementalDamage = true;
    const auto build = [&] {
        jewel::detail::measureWidget(root, kViewport);
        jewel::detail::arrangeWidget(root, Rect{0.0f, 0.0f, kViewport.width, kViewport.height});
        return composer.build(root, config);
    };
    REQUIRE(build().items.size() == 130);
    root.removeLast();
    const auto removed = build();
    CHECK(removed.items.size() == 129);
    CHECK(removed.damage.bounds.bottom() >= 260.0f);
    root.opacity(0.0f);
    CHECK(build().damage.entireTarget);
    root.opacity(1.0f);
    CHECK_FALSE(build().damage.bounds.isEmpty());
}

TEST_CASE("Incremental damage covers what changed and what disappeared", "[scenecache]") {
    Dispatcher dispatcher;
    Tree tree(dispatcher, textStyle());
    layoutTree(tree);

    SceneBuildOptions damagedOptions = options();
    damagedOptions.incrementalDamage = true;

    SceneComposer composer;
    const jewel::render::SceneSnapshot warm = composer.build(*tree.root, damagedOptions);
    REQUIRE_FALSE(warm.damage.entireTarget);
    // 第一帧把整棵树都算进脏区：之前没有任何内容可用。
    REQUIRE_FALSE(warm.damage.bounds.isEmpty());

    // 没有任何变化时脏区为空：这一帧后端可以完全跳过重绘。
    const jewel::render::SceneSnapshot idle = composer.build(*tree.root, damagedOptions);
    CHECK(idle.damage.bounds.isEmpty());

    // 改一个控件的颜色：脏区必须盖住它画出来的矩形（这里是最上面那几张卡片之一）。
    const jewel::Rect target = tree.boxes[2]->layoutBounds();
    tree.boxes[2]->recolor(SolidBrush{Color::fromHex(0xFFFF0000)});
    const jewel::render::SceneSnapshot repainted = composer.build(*tree.root, damagedOptions);
    REQUIRE_FALSE(repainted.damage.bounds.isEmpty());
    // 卡片自己只画 200 宽的矩形，槽位是整列宽；脏区应覆盖画出来的部分而不是整个槽位。
    CHECK_FALSE(repainted.damage.entireTarget);
    CHECK(repainted.damage.bounds == (Rect{target.x, target.y, 200.0f, 30.0f}));

    // 移除一个控件：旧内容占据的像素也必须在脏区里，否则重绘后还留着它的残影。
    const jewel::Rect removedBounds = tree.label->layoutBounds();
    tree.root->removeLast();
    layoutTree(tree);
    const jewel::render::SceneSnapshot removed = composer.build(*tree.root, damagedOptions);
    REQUIRE_FALSE(removed.damage.bounds.isEmpty());
    CHECK(removed.damage.bounds.y <= removedBounds.y);
    CHECK(removed.damage.bounds.bottom() >= removedBounds.bottom());
}

TEST_CASE("Input and identity changes neither request frames nor widen later damage",
          "[scenecache]") {
    using jewel::detail::WidgetAccess;
    Dispatcher dispatcher;
    Tree tree(dispatcher, textStyle());
    layoutTree(tree);
    auto config = options();
    config.incrementalDamage = true;
    SceneComposer composer;
    composer.build(*tree.root, config);
    WidgetAccess::takeFrameRequest(*tree.root);
    const auto stamp = WidgetAccess::subtreeStamp(*tree.root);
    const auto version = tree.root->propertyVersion();
    tree.root->key("list").tag(42);
    tree.root->cursor(jewel::CursorShape::Hand).hitTestVisible(false);
    tree.boxes[0]->hitTestShape(jewel::rectShape(Rect{0.0f, 0.0f, 10.0f, 10.0f}));
    CHECK(tree.root->propertyVersion() > version);
    CHECK(WidgetAccess::subtreeStamp(*tree.root) == stamp);
    CHECK_FALSE(WidgetAccess::takeFrameRequest(*tree.root));

    tree.boxes[2]->invalidatePaint();
    CHECK(WidgetAccess::takeFrameRequest(*tree.root));
    CHECK_FALSE(WidgetAccess::takeFrameRequest(*tree.root));
    CHECK_FALSE(WidgetAccess::layoutRequested(*tree.root));
    const auto scene = composer.build(*tree.root, config);
    CHECK(scene.damage.bounds == (Rect{0.0f, 60.0f, 200.0f, 30.0f}));
}

TEST_CASE("A moved subtree reuses its cache when the ancestor clip changes", "[scenecache]") {
    Dispatcher dispatcher;
    Ref<ClipHost> host(new ClipHost(dispatcher));
    Ref<Box> box(
        new Box(dispatcher, Size{80.0f, 30.0f}, SolidBrush{Color::fromHex(0xFF6750A4)}));
    box->horizontalAlignment(jewel::HorizontalAlignment::Left);
    Ref<Label> label(new Label(dispatcher, "移动文本", textStyle()));
    label->horizontalAlignment(jewel::HorizontalAlignment::Left);
    host->add(Ref<Widget>(box));
    host->add(Ref<Widget>(label));

    const auto layoutHost = [&host] {
        jewel::detail::measureWidget(*host, kViewport);
        jewel::detail::arrangeWidget(
            *host, Rect{0.0f, 0.0f, kViewport.width, kViewport.height});
    };
    layoutHost();

    SceneComposer incremental;
    REQUIRE_FALSE(incremental.build(*host, options()).items.empty());

    // 容器变宽并平移子控件：子片段只发生平移与裁剪矩形变化，应整段复用并与全量构建一致。
    host->update(320.0f, 24.0f);
    layoutHost();
    const jewel::render::SceneSnapshot grown = incremental.build(*host, options());
    SceneComposer freshGrown;
    CHECK(signature(grown) == signature(freshGrown.build(*host, options())));

    // 再缩小裁剪并移回：裁剪之外的旧范围也必须由增量重绘正确覆盖。
    host->update(200.0f, 4.0f);
    layoutHost();
    const jewel::render::SceneSnapshot shrunk = incremental.build(*host, options());
    SceneComposer freshShrunk;
    CHECK(signature(shrunk) == signature(freshShrunk.build(*host, options())));
}

TEST_CASE("A subtree clipped out entirely rebuilds when it scrolls back", "[scenecache]") {
    Dispatcher dispatcher;
    Ref<ClipHost> host(new ClipHost(dispatcher));
    Ref<Box> box(
        new Box(dispatcher, Size{80.0f, 30.0f}, SolidBrush{Color::fromHex(0xFF6750A4)}));
    box->horizontalAlignment(jewel::HorizontalAlignment::Left);
    // 图标槽这类自身带裁剪的子控件：滚出外层裁剪后交集为空，整段绘制被跳过。
    box->clipToBounds(true);
    host->add(Ref<Widget>(box));
    const auto layoutHost = [&host] {
        jewel::detail::measureWidget(*host, kViewport);
        jewel::detail::arrangeWidget(
            *host, Rect{0.0f, 0.0f, kViewport.width, kViewport.height});
    };
    layoutHost();

    SceneComposer incremental;
    REQUIRE(incremental.build(*host, options()).items.size() == 1);

    // 子控件完全滚出裁剪区：这一帧它没有条目，但片段缓存不能把“空”记成有效内容。
    host->update(200.0f, 240.0f);
    layoutHost();
    CHECK(incremental.build(*host, options()).items.empty());

    // 滚回来以后必须重新绘制，并与从未缓存过的全量构建一致。
    host->update(200.0f, 4.0f);
    layoutHost();
    const jewel::render::SceneSnapshot restored = incremental.build(*host, options());
    REQUIRE(restored.items.size() == 1);
    SceneComposer fresh;
    CHECK(signature(restored) == signature(fresh.build(*host, options())));
}

TEST_CASE("Empty scissor intersections skip recording but preserve reentry damage", "[scenecache]") {
    Dispatcher dispatcher;
    Ref<ClipHost> host(new ClipHost(dispatcher));
    Ref<Box> box(new Box(dispatcher, Size{80.0f, 30.0f}, SolidBrush{Color::fromHex(0xFF6750A4)}));
    box->horizontalAlignment(jewel::HorizontalAlignment::Left);
    box->clipToBounds(true);
    host->add(box);
    host->update(200.0f, 240.0f);
    jewel::detail::measureWidget(*host, kViewport);
    jewel::detail::arrangeWidget(*host, Rect{0, 0, kViewport.width, kViewport.height});
    SceneComposer composer;
    auto config = options();
    config.incrementalDamage = true;
    const auto build = [&] { return composer.build(*host, config); };
    REQUIRE(build().items.empty());
    CHECK(composer.stats().clippedOut == 0);
    CHECK(box->ownDisplayList().empty());

    // 布局槽仍在屏外，变换后仅有 20 DIP 落入裁剪区。
    box->transform(Transform2D::translation({-60.0f, 0.0f}));
    const auto partial = build();
    REQUIRE(partial.items.size() == 1);
    const Rect visible{180.0f, 0.0f, 20.0f, 30.0f};
    CHECK(partial.items[0].clip == visible);
    CHECK(partial.damage.bounds.intersected(visible) == visible);
    box->transform(Transform2D::identity());
    const auto gone = build();
    CHECK(gone.items.empty());
    CHECK(gone.damage.bounds.intersected(visible) == visible);
    box->recolor(SolidBrush{Color::fromHex(0xFFFF0000)});
    CHECK(build().damage.bounds.isEmpty());
    CHECK(box->isPaintDirty());
    box->transform(Transform2D::translation({-60.0f, 0.0f}));
    const auto restored = build();
    REQUIRE(restored.items.size() == 1);
    CHECK(restored.items[0].brush.hash() != partial.items[0].brush.hash());
    CHECK(restored.damage.bounds.intersected(visible) == visible);
    CHECK(build().damage.bounds.isEmpty());
}

TEST_CASE("An unclipped offscreen parent may draw descendants inside the clip", "[scenecache]") {
    Dispatcher dispatcher;
    Ref<ClipHost> host(new ClipHost(dispatcher));
    Ref<ClipHost> branch(new ClipHost(dispatcher));
    Ref<Box> box(new Box(dispatcher, Size{80.0f, 30.0f}, SolidBrush{Color::fromHex(0xFF6750A4)}));
    branch->add(box);
    branch->update(100.0f, -230.0f);
    host->add(branch);
    host->update(200.0f, 240.0f);
    jewel::detail::measureWidget(*host, kViewport);
    jewel::detail::arrangeWidget(*host, Rect{0, 0, kViewport.width, kViewport.height});
    SceneComposer composer;
    REQUIRE(composer.build(*host, options()).items.empty());
    CHECK(box->ownDisplayList().empty());
    branch->clipToBounds(false);
    const auto overflow = composer.build(*host, options());
    REQUIRE(overflow.items.size() == 1);
    CHECK(overflow.items[0].transform.dx == 10.0f);
}

TEST_CASE("Scrolling an ancestor restores a culled grandchild without a content change", "[scenecache]") {
    Dispatcher dispatcher;
    Ref<ClipHost> host(new ClipHost(dispatcher));
    Ref<ClipHost> branch(new ClipHost(dispatcher));
    Ref<Box> box(new Box(dispatcher, Size{80.0f, 30.0f}, SolidBrush{Color::fromHex(0xFF6750A4)}));
    box->clipToBounds(true);
    branch->clipToBounds(false);
    branch->add(box);
    host->add(branch);
    SceneComposer composer;
    const auto scroll = [&](float offset) {
        host->update(200.0f, offset);
        jewel::detail::measureWidget(*host, kViewport);
        jewel::detail::arrangeWidget(*host, Rect{0, 0, kViewport.width, kViewport.height});
        return composer.build(*host, options());
    };
    REQUIRE(scroll(240.0f).items.empty());
    REQUIRE(box->ownDisplayList().empty());
    const auto restored = scroll(0.0f);
    REQUIRE(restored.items.size() == 1);
    SceneComposer fresh;
    CHECK(signature(restored) == signature(fresh.build(*host, options())));
}

TEST_CASE("Visible child changes survive parent cache rebuilds", "[scenecache]") {
    Dispatcher dispatcher;
    Tree tree(dispatcher, textStyle());
    layoutTree(tree);
    auto config = options();
    config.incrementalDamage = true;
    SceneComposer composer;
    const auto build = [&] { return composer.build(*tree.root, config); };
    const auto warm = build();
    auto& child = *tree.boxes[2];
    const Rect old{0.0f, 60.0f, 200.0f, 30.0f};
    SECTION("arrange alone moves pixels without changing the property version") {
        const auto version = child.propertyVersion();
        jewel::detail::arrangeWidget(child, {300.0f, 60.0f, 200.0f, 30.0f});
        REQUIRE(child.propertyVersion() == version);
        const auto moved = build();
        CHECK_FALSE(moved.damage.entireTarget);
        CHECK(moved.damage.bounds == (Rect{0.0f, 60.0f, 500.0f, 30.0f}));
        REQUIRE(moved.damage.rects.size() == 2);
        CHECK(moved.damage.rects.front() == old);
        CHECK(moved.damage.rects.back() == (Rect{300.0f, 60.0f, 200.0f, 30.0f}));
    }
    SECTION("a hidden child skips the visitor but must be erased and restored") {
        child.opacity(0.0f);
        const auto hidden = build();
        CHECK(hidden.items.size() + 1 == warm.items.size());
        CHECK(hidden.damage.bounds.intersected(old) == old);
        child.opacity(1.0f);
        const auto restored = build();
        CHECK(restored.damage.bounds.intersected(old) == old);
        CHECK(signature(restored) == signature(warm));
    }
    SECTION("enabling damage after a full build establishes fresh history") {
        composer.build(*tree.root, options());
        CHECK(build().damage.entireTarget);
        child.invalidatePaint();
        CHECK(build().damage.bounds == old);
    }
    CHECK(build().damage.bounds.isEmpty());
}

TEST_CASE("Glyph paint positions follow widget order across cache reuse", "[scenecache]") {
    if (jewel::test::testFontPath().empty()) {
        WARN("the test font is missing; skipping");
        return;
    }
    Dispatcher dispatcher;
    Tree tree(dispatcher, textStyle());
    layoutTree(tree);

    SceneComposer incremental;
    const jewel::render::SceneSnapshot first = incremental.build(*tree.root, options());
    REQUIRE(first.glyphs.size() == 1);
    REQUIRE(first.glyphPositions.size() == first.glyphs.size());
    // 文字画在 6 个盒子（6 个形状条目）之后。
    CHECK(first.glyphPositions[0] == 6);

    // 改中间一行的颜色：其它盒子走片段拼接，文字位置仍是它前面那几个形状。
    tree.boxes[2]->recolor(SolidBrush{Color::fromHex(0xFFFF0000)});
    const jewel::render::SceneSnapshot second = incremental.build(*tree.root, options());
    REQUIRE(second.glyphPositions.size() == second.glyphs.size());
    CHECK(second.glyphPositions[0] == 6);

    SceneComposer fresh;
    const jewel::render::SceneSnapshot expected = fresh.build(*tree.root, options());
    CHECK(second.glyphPositions == expected.glyphPositions);
}

TEST_CASE("A cached subtree keeps its glyph paint positions when spliced", "[scenecache]") {
    if (jewel::test::testFontPath().empty()) {
        WARN("the test font is missing; skipping");
        return;
    }
    Dispatcher dispatcher;
    Ref<Column> root(new Column(dispatcher));
    Ref<Box> lead(new Box(dispatcher, Size{100.0f, 20.0f}, SolidBrush{Color::fromHex(0xFF6750A4)}));
    Ref<Tag> tag(new Tag(dispatcher, textStyle()));
    Ref<Box> cover(new Box(dispatcher, Size{100.0f, 20.0f}, SolidBrush{Color::fromHex(0xFF333333)}));
    root->add(lead);
    root->add(Ref<Widget>(tag));
    root->add(Ref<Widget>(cover));
    jewel::detail::measureWidget(*root, kViewport);
    jewel::detail::arrangeWidget(*root, Rect{0.0f, 0.0f, kViewport.width, kViewport.height});

    SceneComposer incremental;
    const jewel::render::SceneSnapshot first = incremental.build(*root, options());
    REQUIRE(first.glyphPositions.size() == first.glyphs.size());
    REQUIRE(first.glyphPositions.size() == 1);
    // Tag 的容器形状（第 2 个形状条目）之后画它的文字。
    CHECK(first.glyphPositions[0] == 2);

    // 只改首尾两个盒子：Tag 的片段整段拼接进来，字形位置仍按拼接点算对。
    lead->recolor(SolidBrush{Color::fromHex(0xFF000001)});
    cover->recolor(SolidBrush{Color::fromHex(0xFF000002)});
    const jewel::render::SceneSnapshot second = incremental.build(*root, options());
    REQUIRE(second.glyphPositions.size() == second.glyphs.size());
    CHECK(second.glyphPositions[0] == 2);

    SceneComposer fresh;
    const jewel::render::SceneSnapshot expected = fresh.build(*root, options());
    CHECK(second.glyphPositions == expected.glyphPositions);
}