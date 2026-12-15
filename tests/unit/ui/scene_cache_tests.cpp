// 场景片段缓存的等价性检查：缓存命中时拼进来的是上一帧的条目，因此"增量构建"与
// "全新构建"必须产出同一份场景。每个用例都拿一个从未构建过的合成器当预言机。

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/text/font.hpp>
#include <jewel/text/text_layout.hpp>
#include <jewel/text/text_style.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>
#include <cmath>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "support/test_font.hpp"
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

} // namespace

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
    tree.boxes[1]->setProperty(Widget::OpacityKey, 0.5f);
    const jewel::render::SceneSnapshot faded = incremental.build(*tree.root, options());
    {
        SceneComposer fresh;
        CHECK(signature(faded) == signature(fresh.build(*tree.root, options())));
    }

    // 转一个控件：环境里的变换变了，缓存必须失效。
    tree.boxes[3]->setProperty(Widget::TransformKey, Transform2D::rotation(0.25f));
    const jewel::render::SceneSnapshot rotated = incremental.build(*tree.root, options());
    {
        SceneComposer fresh;
        CHECK(signature(rotated) == signature(fresh.build(*tree.root, options())));
    }
}

TEST_CASE("A cached scene matches a fresh build under a clipping ancestor", "[scenecache]") {
    Dispatcher dispatcher;
    Tree tree(dispatcher, textStyle());
    tree.root->setProperty(Widget::ClipToBoundsKey, true);
    layoutTree(tree);

    SceneComposer incremental;
    REQUIRE_FALSE(incremental.build(*tree.root, options()).items.empty());
    tree.boxes[4]->recolor(SolidBrush{Color::fromHex(0xFF0000FF)});
    const jewel::render::SceneSnapshot cached = incremental.build(*tree.root, options());

    SceneComposer fresh;
    CHECK(signature(cached) == signature(fresh.build(*tree.root, options())));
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
    CHECK(repainted.damage.bounds.x <= target.x);
    CHECK(repainted.damage.bounds.y <= target.y);
    CHECK(repainted.damage.bounds.right() >= target.x + 200.0f);
    CHECK(repainted.damage.bounds.bottom() >= target.y + 30.0f);
    CHECK(repainted.damage.bounds.width < kViewport.width);

    // 移除一个控件：旧内容占据的像素也必须在脏区里，否则重绘后还留着它的残影。
    const jewel::Rect removedBounds = tree.label->layoutBounds();
    tree.root->removeLast();
    layoutTree(tree);
    const jewel::render::SceneSnapshot removed = composer.build(*tree.root, damagedOptions);
    REQUIRE_FALSE(removed.damage.bounds.isEmpty());
    CHECK(removed.damage.bounds.y <= removedBounds.y);
    CHECK(removed.damage.bounds.bottom() >= removedBounds.bottom());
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