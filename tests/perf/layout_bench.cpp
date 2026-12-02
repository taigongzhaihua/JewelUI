// Budget check for the layout engine. Two things regress quietly here: a cached
// pass that still re-measures the whole tree, and a tree size where even the cached
// pass becomes expensive. Timings are only enforced in release builds; debug runs
// print them.

#include <jewel/ui/layout.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <chrono>
#include <cstdint>
#include <utility>
#include <vector>

namespace {

/// List entries plus the root, the header and the list itself.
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

/// Lays its children out in a single column, which is what a list looks like.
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
            // Pass the remaining height down, so a taller viewport really changes
            // every child's constraint.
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

/// Root with a header and a long list: 1 + 1 + count nodes.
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
    WARN("cached layout pass: " << cached << " ms for kNodes nodes");
#if defined(NDEBUG)
    CHECK(cached < 2.0);
#endif
}

TEST_CASE("A full layout pass stays in budget", "[perf][layout]") {
    Dispatcher dispatcher;
    LayoutTree tree(dispatcher, kCount);
    LayoutEngine engine;

    // Warm up so the first pass's allocation is not part of the measurement.
    engine.layout(*tree.root, Size{1280.0f, 720.0f});

    const auto start = std::chrono::steady_clock::now();
    // Every pass uses a different width, so the constraint reaches every child and
    // nothing can be cached.
    for (int pass = 0; pass < 5; ++pass) {
        const float width = 1280.0f + static_cast<float>(pass + 1);
        engine.layout(*tree.root, Size{width, 720.0f});
        CHECK(engine.stats().measured == kNodes);
    }
    const auto end = std::chrono::steady_clock::now();

    const double full = milliseconds(end - start) / 5.0;
    WARN("full layout pass: " << full << " ms for kNodes nodes");
#if defined(NDEBUG)
    CHECK(full < 10.0);
#endif
}
