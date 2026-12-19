// 布局引擎的预算检查。这里有两件事会悄悄退化：缓存通道仍在重新测量整棵树，以及
// 树规模大到连缓存通道都变得昂贵。时间断言只在 release 构建中生效；debug 构建
// 只打印耗时。

#include <jewel/ui/layout.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <chrono>
#include <cstdint>
#include <utility>
#include <vector>

#include "ui/layout_data.hpp"

namespace {

// 列表条目数加上根、头部与列表本身。
constexpr int kCount = 1000;
constexpr std::size_t kNodes = static_cast<std::size_t>(kCount) + 3;

using jewel::Dispatcher;
using jewel::LayoutEngine;
using jewel::LayoutResult;
using jewel::Ref;
using jewel::Size;
using jewel::Widget;

class Leaf : public Widget {
public:
    Leaf(Dispatcher& dispatcher, Size content) : Widget(dispatcher), content_(content) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<Leaf>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

protected:
    Size measure(Size availableSize) override {
        (void)availableSize;
        return content_;
    }

private:
    Size content_;
};

// 把子控件排成单列，这正是列表的形态。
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
            // 把剩余高度逐级传下去，这样视口变高时每个子控件的约束都会真正改变。
            const Size remaining{availableSize.width,
                                 std::max(availableSize.height - height, 0.0f)};
            const Size childSize = jewel::detail::measureWidget(*child, remaining);
            width = std::max(width, childSize.width);
            height += childSize.height;
        }
        return Size{width, height};
    }

    void arrange(jewel::Rect finalRect) override {
        float y = finalRect.y;
        for (const Ref<Widget>& child : children()) {
            const float height = child->desiredSize().height;
            jewel::detail::arrangeWidget(*child,
                                         jewel::Rect{finalRect.x, y, finalRect.width, height});
            y += height;
        }
    }
};

// 根节点带一个头部与一个长列表：1 + 1 + count 个节点。
struct LayoutTree {
    explicit LayoutTree(Dispatcher& dispatcher, int count) : root(new Column(dispatcher)) {
        list = Ref<Column>(new Column(dispatcher));
        for (int index = 0; index < count; ++index) {
            list->add(Ref<Widget>(new Leaf(dispatcher, Size{120.0f, 18.0f})));
        }
        root->add(Ref<Widget>(new Leaf(dispatcher, Size{200.0f, 32.0f})));
        root->add(list);
    }

    Ref<Column> root;
    Ref<Column> list;
};

std::uint64_t measureCountOf(const Widget& root) {
    std::uint64_t total = root.measureCount();
    for (const Ref<Widget>& child : root.children()) {
        total += measureCountOf(*child);
    }
    return total;
}

double milliseconds(std::chrono::steady_clock::duration span) {
    return std::chrono::duration<double, std::milli>(span).count();
}

} // namespace

TEST_CASE("Deep tree invalidation propagates to the root", "[perf][layout]") {
    Dispatcher dispatcher;
    Ref<Column> root(new Column(dispatcher));
    Ref<Column> leaf = root;
    for (int i = 0; i < 63; ++i) {
        Ref<Column> child(new Column(dispatcher));
        leaf->add(child);
        leaf = child;
    }
    const auto light = jewel::Theme::light();
    const auto dark = jewel::Theme::dark();
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 100000; ++i) {
        leaf->invalidateMeasure();
    }
    const auto middle = std::chrono::steady_clock::now();
    for (int i = 0; i < 1000; ++i) {
        root->theme(i % 2 == 0 ? dark : light);
    }
    const auto end = std::chrono::steady_clock::now();
    WARN("64 nodes: 100000 leaf invalidations " << milliseconds(middle - start)
         << " ms, 1000 theme changes " << milliseconds(end - middle) << " ms");
    CHECK(leaf->theme() == light);
}

TEST_CASE("A cached layout pass does not re-measure", "[perf][layout]") {
    Dispatcher dispatcher;
    LayoutTree tree(dispatcher, kCount);
    LayoutEngine engine;

    const LayoutResult first = engine.layout(*tree.root, Size{1280.0f, 720.0f});
    REQUIRE(first.isValid());
    CHECK(first.nodes().size() == kNodes);
    CHECK(engine.stats().measured == kNodes);
    const std::uint64_t measures = measureCountOf(*tree.root);

    const auto cachedStart = std::chrono::steady_clock::now();
    for (int pass = 0; pass < 10; ++pass) {
        const LayoutResult result = engine.layout(*tree.root, Size{1280.0f, 720.0f});
        REQUIRE(result.nodes().size() == kNodes);
    }
    const auto cachedEnd = std::chrono::steady_clock::now();

    CHECK(engine.stats().measured == 0);
    CHECK(engine.stats().reused == kNodes);
    CHECK(measureCountOf(*tree.root) == measures);

    const double cached = milliseconds(cachedEnd - cachedStart) / 10.0;
    WARN("cached layout pass: " << cached << " ms for " << kNodes << " nodes");
#if defined(NDEBUG)
    CHECK(cached < 2.0);
#endif
}

TEST_CASE("A full layout pass stays in budget", "[perf][layout]") {
    Dispatcher dispatcher;
    LayoutTree tree(dispatcher, kCount);
    LayoutEngine engine;

    // 先预热，避免首次分配进入测量结果。
    engine.layout(*tree.root, Size{1280.0f, 720.0f});

    const auto start = std::chrono::steady_clock::now();
    // 每次传使用不同宽度，使约束逐级到达每个子控件，无法命中缓存。
    for (int pass = 0; pass < 5; ++pass) {
        const float width = 1280.0f + static_cast<float>(pass + 1);
        engine.layout(*tree.root, Size{width, 720.0f});
        CHECK(engine.stats().measured == kNodes);
    }
    const auto end = std::chrono::steady_clock::now();

    const double full = milliseconds(end - start) / 5.0;
    WARN("full layout pass: " << full << " ms for " << kNodes << " nodes");
#if defined(NDEBUG)
    CHECK(full < 10.0);
#endif
}

TEST_CASE("Window layout has no snapshot overhead", "[perf][layout]") {
    Dispatcher dispatcher;
    LayoutTree tree(dispatcher, kCount);
    const auto layout = [&](float width) {
        return jewel::detail::LayoutAccess::layoutInPlace(*tree.root, Size{width, 720.0f}, 1.0f);
    };
    REQUIRE(layout(1280.0f).measured == kNodes);
    const auto start = std::chrono::steady_clock::now();
    for (int pass = 0; pass < 10; ++pass) {
        CHECK(layout(1280.0f).measured == 0);
    }
    const auto middle = std::chrono::steady_clock::now();
    for (int pass = 0; pass < 5; ++pass) {
        CHECK(layout(1280.0f + static_cast<float>(pass + 1)).measured == kNodes);
    }
    const auto end = std::chrono::steady_clock::now();
    WARN("window cached: " << milliseconds(middle - start) / 10.0
                           << " ms, full: " << milliseconds(end - middle) / 5.0 << " ms");
}
