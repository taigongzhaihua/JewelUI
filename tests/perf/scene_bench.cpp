// 逐帧重建场景的预算检查：动画帧的形态是"只有一个控件的显示列表过期，其余全部命中
// 录制缓存"，但整棵树仍要被压平成显示列表、再压平成场景条目。这两步决定了动画期间
// UI 线程的每帧成本。
//
// 时间断言只在 release 构建中生效；debug 构建只打印耗时。

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/paint_context.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <chrono>
#include <memory>
#include <utility>
#include <vector>

#include "render/api/scene_builder.hpp"
#include "ui/paint_internal.hpp"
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
using jewel::Widget;
using jewel::detail::SceneBuildOptions;
using jewel::detail::SceneComposer;

// 一屏内容远远大于一张卡片，因此没有任何条目会被调度到视口之外。
constexpr Size kViewport{3840.0f, 2160.0f};
constexpr int kCards = 200;
constexpr int kPasses = 20;

double milliseconds(std::chrono::steady_clock::duration span) {
    return std::chrono::duration<double, std::milli>(span).count();
}

// 一张卡片画两条指令：背景与图标，接近真实控件的指令密度。
class Card : public Widget {
public:
    Card(Dispatcher& dispatcher, Size content) : Widget(dispatcher), content_(content) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<Card>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

protected:
    Size measure(Size availableSize) override {
        (void)availableSize;
        return content_;
    }

    void paint(jewel::PaintContext& context) override {
        const Rect box{0.0f, 0.0f, content_.width, content_.height};
        context.drawShape(rectShape(box, CornerRadii::uniform(12.0f)), background_);
        context.drawShape(rectShape(Rect{16.0f, 16.0f, 32.0f, 32.0f}, CornerRadii::uniform(16.0f)),
                          accent_);
    }

private:
    Size content_;
    Brush background_ = SolidBrush{Color::fromHex(0xFFFEF7FF)};
    Brush accent_ = SolidBrush{Color::fromHex(0xFF6750A4)};
};

// 单列容器：卡片按行排布，正好是一条长列表的形状。
class Column : public Widget {
public:
    explicit Column(Dispatcher& dispatcher) : Widget(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<Column>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    void add(Ref<Widget> child) {
        std::vector<Ref<Widget>> next(children().begin(), children().end());
        next.push_back(std::move(child));
        setChildren(std::move(next));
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

struct CardList {
    explicit CardList(Dispatcher& dispatcher) : root(new Column(dispatcher)) {
        for (int index = 0; index < kCards; ++index) {
            Ref<Card> card(new Card(dispatcher, Size{1180.0f, 96.0f}));
            cards.push_back(card);
            root->add(Ref<Widget>(card));
        }
    }

    Ref<Column> root;
    std::vector<Ref<Card>> cards;
};

SceneBuildOptions options() {
    SceneBuildOptions value;
    value.viewport = kViewport;
    value.dpiScale = 1.0f;
    // 窗口就是这么用的：场景带脏区，后端将来据此做增量重绘。
    value.incrementalDamage = true;
    return value;
}

} // namespace

namespace {

// 只走遍历、不产出任何东西的接收者：用来把遍历开销与解释开销分开。
class NullVisitor final : public jewel::detail::PaintVisitor {
public:
    void pushTransform(const jewel::Transform2D&) override {}

    void popTransform() override {}

    void pushClip(const jewel::Shape&, bool) override {}

    void popClip() override {}

    void pushLayer(float, float) override {}

    void popLayer() override {}

    void play(const jewel::DisplayList&) override {}
};

} // namespace

TEST_CASE("Walking the tree without interpreting it stays cheap", "[perf][scene]") {
    Dispatcher dispatcher;
    CardList tree(dispatcher);
    jewel::detail::measureWidget(*tree.root, kViewport);
    jewel::detail::arrangeWidget(*tree.root, Rect{0.0f, 0.0f, kViewport.width, kViewport.height});

    double best = 1e9;
    for (int pass = 0; pass < kPasses; ++pass) {
        NullVisitor visitor;
        const auto start = std::chrono::steady_clock::now();
        jewel::detail::WidgetAccess::visitPaint(*tree.root, visitor);
        const auto end = std::chrono::steady_clock::now();
        best = std::min(best, milliseconds(end - start));
    }
    WARN("traversal only: " << best << " ms");
#if defined(NDEBUG)
    // 实测 0.010 ms。遍历本身不是瓶颈，逐条解释与条目复制才是。
    CHECK(best < 0.2);
#endif
}

TEST_CASE("Rebuilding a scene after one control repaints stays cheap", "[perf][scene]") {
    Dispatcher dispatcher;
    CardList tree(dispatcher);
    jewel::detail::measureWidget(*tree.root, kViewport);
    jewel::detail::arrangeWidget(*tree.root, Rect{0.0f, 0.0f, kViewport.width, kViewport.height});

    SceneComposer composer;
    const jewel::render::SceneSnapshot warm = composer.build(*tree.root, options());
    REQUIRE(warm.items.size() >= static_cast<std::size_t>(kCards) * 2u);

    Card& animated = *tree.cards[kCards / 2];
    const auto start = std::chrono::steady_clock::now();
    for (int pass = 0; pass < kPasses; ++pass) {
        animated.invalidatePaint();
        const jewel::render::SceneSnapshot scene = composer.build(*tree.root, options());
        REQUIRE(scene.items.size() == warm.items.size());
    }
    const auto end = std::chrono::steady_clock::now();

    const double each = milliseconds(end - start) / kPasses;
    WARN("scene rebuild after one repaint: " << each << " ms for " << kCards << " cards");
#if defined(NDEBUG)
    // 实测 0.036–0.052 ms。演进：1.22 ms（整树压平 + 记录器逐条增长）→ 0.45–0.65 ms
    // （一次预留到量）→ 0.21–0.27 ms（按子树缓存片段）→ 现在（片段以不可变块共享，
    // 拼接只剩指针复制）。
    CHECK(each < 0.2);
#endif
}

TEST_CASE("Flattening stays proportional to the item count", "[perf][scene]") {
    // 增量重绘让"只有一小块变了"不再整帧上屏，剩下的每帧固定成本主要压在
    // `buildScene()`：把条目压平成实例与批次。这里量它的斜率——每千条目的耗时
    // 应当基本不变，否则大内容（表格、长列表）会先在这里撞墙。
    const auto measure = [](std::size_t count) {
        jewel::render::SceneSnapshot scene;
        scene.viewport = kViewport;
        scene.dpiScale = 1.0f;
        for (std::size_t index = 0; index < count; ++index) {
            jewel::render::ShapeItem entry;
            // 栅格必须落在视口内：视口外的条目会在压平时被裁掉，量不到恒定成本。
            entry.shape = jewel::rectShape(
                Rect{static_cast<float>(index % 200) * 19.0f,
                     static_cast<float>((index / 200) % 100) * 21.0f, 16.0f, 16.0f},
                CornerRadii::uniform(4.0f));
            entry.brush = SolidBrush{Color::fromHex(0xFF6750A4)};
            scene.items.push_back(entry);
        }
        double best = 1e9;
        for (int pass = 0; pass < kPasses; ++pass) {
            const auto start = std::chrono::steady_clock::now();
            const jewel::render::BuiltScene built = jewel::render::buildScene(scene);
            const auto end = std::chrono::steady_clock::now();
            REQUIRE(built.instances.size() == count);
            best = std::min(best, milliseconds(end - start));
        }
        return best;
    };

    const double small = measure(500);
    const double large = measure(8000);
    WARN("flatten: " << small * 1000.0 / 500.0 << " us per 1000 items (500 items: "
                     << small << " ms), " << large * 1000.0 / 8000.0
                     << " us per 1000 items (8000 items: " << large << " ms)");
#if defined(NDEBUG)
    // 实测约 40–60 µs / 1000 条目：线性、且 8000 条目仍在一帧预算内。
    CHECK(large * 1000.0 / 8000.0 < 200.0);
#endif
}

TEST_CASE("Reusing flattened blocks beats re-flattening them", "[perf][scene]") {
    // 大内容页面的稳态帧只改一个子树：其余条目跨帧共享同一批不可变块。这里量
    // 缓存把这些块整块搬过去（实例一次拷贝 + 批次下标平移）与逐条目重压的差距。
    jewel::render::SceneSnapshot scene;
    scene.viewport = kViewport;
    scene.dpiScale = 1.0f;
    constexpr std::size_t kBlocks = 8;
    constexpr std::size_t kPerBlock = 1000;
    for (std::size_t block = 0; block < kBlocks; ++block) {
        auto items = std::make_shared<std::vector<jewel::render::ShapeItem>>();
        items->reserve(kPerBlock);
        for (std::size_t index = 0; index < kPerBlock; ++index) {
            jewel::render::ShapeItem entry;
            const std::size_t ordinal = block * kPerBlock + index;
            entry.shape = jewel::rectShape(
                Rect{static_cast<float>(ordinal % 200) * 19.0f,
                     static_cast<float>((ordinal / 200) % 100) * 21.0f, 16.0f, 16.0f},
                CornerRadii::uniform(4.0f));
            entry.brush = SolidBrush{Color::fromHex(0xFF6750A4)};
            items->push_back(std::move(entry));
        }
        scene.items.appendBlock(std::move(items));
    }
    REQUIRE(scene.items.size() == kBlocks * kPerBlock);

    // 逐条目全量压平。
    double full = 1e9;
    for (int pass = 0; pass < kPasses; ++pass) {
        const auto start = std::chrono::steady_clock::now();
        const jewel::render::BuiltScene built = jewel::render::buildScene(scene);
        const auto end = std::chrono::steady_clock::now();
        REQUIRE(built.instances.size() == kBlocks * kPerBlock);
        full = std::min(full, milliseconds(end - start));
    }

    // 块级复用：第一遍填缓存，之后每遍只拼接。
    jewel::render::SceneFlattenCache cache;
    jewel::render::BuiltScene cached;
    cache.build(scene, cached);
    double reused = 1e9;
    for (int pass = 0; pass < kPasses; ++pass) {
        const auto start = std::chrono::steady_clock::now();
        cache.build(scene, cached);
        const auto end = std::chrono::steady_clock::now();
        REQUIRE(cached.instances.size() == kBlocks * kPerBlock);
        reused = std::min(reused, milliseconds(end - start));
    }
    REQUIRE(cache.reusedBlocks() == kBlocks);

    WARN("flatten " << kBlocks * kPerBlock << " items: full " << full << " ms, reused "
                    << reused << " ms (" << full / reused << "x)");
#if defined(NDEBUG)
    // 实测 8 万条目：全量约 36 ms，复用约 2 ms（十几倍）；门槛留足余量。
    CHECK(reused < full * 0.5);
#endif
}

TEST_CASE("Flattening a scene into GPU instances stays cheap", "[perf][scene]") {
    Dispatcher dispatcher;
    CardList tree(dispatcher);
    jewel::detail::measureWidget(*tree.root, kViewport);
    jewel::detail::arrangeWidget(*tree.root, Rect{0.0f, 0.0f, kViewport.width, kViewport.height});

    SceneComposer composer;
    const jewel::render::SceneSnapshot scene = composer.build(*tree.root, options());
    REQUIRE_FALSE(scene.items.empty());

    std::size_t drawCalls = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int pass = 0; pass < kPasses; ++pass) {
        const jewel::render::BuiltScene built = jewel::render::buildScene(scene);
        REQUIRE_FALSE(built.instances.empty());
        drawCalls = built.batches.size();
    }
    const auto end = std::chrono::steady_clock::now();

    const double each = milliseconds(end - start) / kPasses;
    WARN("flatten to instances: " << each << " ms for " << scene.items.size() << " items, "
                                  << drawCalls << " draw calls");
#if defined(NDEBUG)
    CHECK(each < 1.0);
#endif
}
