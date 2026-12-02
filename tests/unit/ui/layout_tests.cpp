#include <jewel/ui/layout.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <catch_amalgamated.hpp>
#include <cstdint>
#include <thread>
#include <utility>
#include <vector>

using jewel::Dispatcher;
using jewel::HorizontalAlignment;
using jewel::LayoutEngine;
using jewel::LayoutNode;
using jewel::LayoutNodeResult;
using jewel::LayoutResult;
using jewel::LayoutSnapshot;
using jewel::LayoutStats;
using jewel::Ref;
using jewel::Size;
using jewel::Thickness;
using jewel::VerticalAlignment;
using jewel::Widget;

namespace {

/// Leaf with a fixed content size and a counter for the layout cache assertions.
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

/// Stacks its children into the same slot and reports the largest one.
class Stack : public Widget {
public:
    explicit Stack(Dispatcher& dispatcher) : Widget(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<Stack>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    Stack& add(Ref<Widget> child) {
        std::vector<Ref<Widget>> next(children().begin(), children().end());
        next.push_back(std::move(child));
        setChildren(std::move(next));
        return *this;
    }

protected:
    Size measure(Size availableSize) override {
        Size desired{};
        for (const Ref<Widget>& child : children()) {
            const Size childSize = jewel::detail::measureWidget(*child, availableSize);
            desired.width = std::max(desired.width, childSize.width);
            desired.height = std::max(desired.height, childSize.height);
        }
        return desired;
    }

    void arrange(jewel::Rect finalRect) override {
        for (const Ref<Widget>& child : children()) {
            jewel::detail::arrangeWidget(*child, finalRect);
        }
    }
};

/// Root control that measures and arranges its single child in a padded box, the
/// way a simple decorator would.
class Frame : public Widget {
public:
    explicit Frame(Dispatcher& dispatcher) : Widget(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<Frame>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }

    Frame& add(Ref<Widget> value) {
        std::vector<Ref<Widget>> next(children().begin(), children().end());
        next.push_back(std::move(value));
        setChildren(std::move(next));
        return *this;
    }

protected:
    Size measure(Size availableSize) override {
        Size desired{};
        for (const Ref<Widget>& child : children()) {
            const Size childSize = jewel::detail::measureWidget(*child, availableSize);
            desired.width = std::max(desired.width, childSize.width);
            desired.height = std::max(desired.height, childSize.height);
        }
        return desired;
    }

    void arrange(jewel::Rect finalRect) override {
        for (const Ref<Widget>& child : children()) {
            jewel::detail::arrangeWidget(*child, finalRect);
        }
    }
};

LayoutStats runLayout(LayoutEngine& engine, Widget& root, Size size) {
    engine.layout(root, size);
    return engine.stats();
}

} // namespace

TEST_CASE("A layout pass measures, arranges and captures the tree", "[layout]") {
    Dispatcher dispatcher;
    Ref<Frame> root(new Frame(dispatcher));
    Ref<Leaf> first(new Leaf(dispatcher, Size{40.0f, 20.0f}));
    Ref<Leaf> second(new Leaf(dispatcher, Size{10.0f, 50.0f}));
    root->add(first);
    Ref<Stack> stack(new Stack(dispatcher));
    stack->add(second);
    root->add(stack);

    LayoutEngine engine;
    const LayoutResult result = engine.layout(*root, Size{200.0f, 100.0f});
    REQUIRE(result.isValid());
    CHECK(result.size() == (Size{200.0f, 100.0f})); // stretched root

    const std::span<const LayoutNode> nodes = result.snapshot().nodes();
    const std::span<const LayoutNodeResult> geometry = result.nodes();
    REQUIRE(nodes.size() == 4); // root, first, stack, second
    CHECK(geometry.size() == nodes.size());
    CHECK(nodes[0].type == Frame::typeTag());
    CHECK(nodes[1].type == Leaf::typeTag());
    CHECK(nodes[2].type == Stack::typeTag());
    CHECK(nodes[3].type == Leaf::typeTag());

    // Children are contiguous: the root has two, the stack has one.
    CHECK(nodes[0].firstChild == 1);
    CHECK(nodes[0].childCount == 2);
    CHECK(nodes[2].firstChild == 3);
    CHECK(nodes[2].childCount == 1);

    // Every node got the slot it was arranged in.
    for (const LayoutNodeResult& node : geometry) {
        CHECK(node.bounds == (jewel::Rect{0.0f, 0.0f, 200.0f, 100.0f}));
    }
    CHECK(engine.stats().nodes == 4);
    CHECK(engine.stats().passes == 1);
    CHECK(engine.stats().measured == 4); // nothing cached yet
    CHECK(engine.stats().reused == 0);
}

TEST_CASE("An unchanged tree hits the measurement cache", "[layout]") {
    Dispatcher dispatcher;
    Ref<Frame> root(new Frame(dispatcher));
    Ref<Leaf> leaf(new Leaf(dispatcher, Size{30.0f, 10.0f}));
    root->add(leaf);

    LayoutEngine engine;
    engine.layout(*root, Size{100.0f, 60.0f});
    const std::uint64_t rootMeasures = root->measureCount();
    const std::uint64_t leafMeasures = leaf->measureCount();
    CHECK(rootMeasures == 1);
    CHECK(leafMeasures == 1);

    const LayoutStats second = runLayout(engine, *root, Size{100.0f, 60.0f});
    CHECK(second.passes == 2);
    CHECK(second.measured == 0);
    CHECK(second.reused == second.nodes);
    CHECK(root->measureCount() == rootMeasures);
    CHECK(leaf->measureCount() == leafMeasures);
}

TEST_CASE("A different constraint re-measures", "[layout]") {
    Dispatcher dispatcher;
    Ref<Frame> root(new Frame(dispatcher));
    Ref<Leaf> leaf(new Leaf(dispatcher, Size{30.0f, 10.0f}));
    root->add(leaf);

    LayoutEngine engine;
    engine.layout(*root, Size{100.0f, 60.0f});
    const std::uint64_t leafMeasures = leaf->measureCount();

    const LayoutStats stats = runLayout(engine, *root, Size{120.0f, 60.0f});
    CHECK(stats.measured == stats.nodes);
    CHECK(leaf->measureCount() == leafMeasures + 1);
}

TEST_CASE("Invalidating a child marks its ancestors dirty", "[layout]") {
    Dispatcher dispatcher;
    Ref<Frame> root(new Frame(dispatcher));
    Ref<Leaf> leaf(new Leaf(dispatcher, Size{30.0f, 10.0f}));
    root->add(leaf);

    LayoutEngine engine;
    engine.layout(*root, Size{100.0f, 60.0f});
    CHECK_FALSE(root->isMeasureDirty());
    CHECK_FALSE(leaf->isMeasureDirty());

    const std::uint64_t rootVersion = root->measureVersion();
    const std::uint64_t leafVersion = leaf->measureVersion();
    leaf->padding(Thickness::all(4.0f));
    CHECK(leaf->isMeasureDirty());
    CHECK(root->isMeasureDirty());
    // Only the measure channels move; the ancestor keeps its version and just gets
    // the dirty flag, which is what defeats its own cache probe.
    CHECK(leaf->measureVersion() == leafVersion + 1);
    CHECK(root->measureVersion() == rootVersion);

    const std::uint64_t leafMeasures = leaf->measureCount();
    const LayoutStats stats = runLayout(engine, *root, Size{100.0f, 60.0f});
    CHECK(stats.measured == 2); // the leaf and the frame that contains it
    CHECK(leaf->measureCount() == leafMeasures + 1);
    // The padded leaf measures 38x18.
    CHECK(leaf->desiredSize() == (Size{38.0f, 18.0f}));
}

TEST_CASE("Alignment places a smaller widget inside its slot", "[layout]") {
    Dispatcher dispatcher;
    Ref<Frame> root(new Frame(dispatcher));
    Ref<Leaf> leaf(new Leaf(dispatcher, Size{40.0f, 20.0f}));
    root->add(leaf);

    LayoutEngine engine;
    engine.layout(*root, Size{100.0f, 100.0f});
    // Stretch is the default and fills the slot.
    CHECK(leaf->layoutBounds() == (jewel::Rect{0.0f, 0.0f, 100.0f, 100.0f}));

    leaf->horizontalAlignment(HorizontalAlignment::Center)
        .verticalAlignment(VerticalAlignment::Center);
    LayoutResult centered = engine.layout(*root, Size{100.0f, 100.0f});
    const LayoutNodeResult& centerNode = centered.nodes()[1];
    CHECK(centerNode.bounds.x == 30.0f);
    CHECK(centerNode.bounds.y == 40.0f);
    CHECK(centerNode.bounds.width == 40.0f);
    CHECK(centerNode.bounds.height == 20.0f);

    leaf->horizontalAlignment(HorizontalAlignment::Right)
        .verticalAlignment(VerticalAlignment::Bottom);
    LayoutResult corner = engine.layout(*root, Size{100.0f, 100.0f});
    CHECK(corner.nodes()[1].bounds.x == 60.0f);
    CHECK(corner.nodes()[1].bounds.y == 80.0f);
}

TEST_CASE("Padding, margins and content bounds are captured", "[layout]") {
    Dispatcher dispatcher;
    Ref<Frame> root(new Frame(dispatcher));
    Ref<Leaf> leaf(new Leaf(dispatcher, Size{40.0f, 20.0f}));
    leaf->padding(Thickness::all(5.0f)).margin(Thickness::all(3.0f));
    root->add(leaf);

    LayoutEngine engine;
    const LayoutResult result = engine.layout(*root, Size{100.0f, 100.0f});
    const LayoutNode& node = result.snapshot().nodes()[1];
    const LayoutNodeResult& geometry = result.nodes()[1];

    CHECK(node.margin == Thickness::all(3.0f));
    CHECK(node.padding == Thickness::all(5.0f));
    CHECK(node.desiredSize == (Size{50.0f, 30.0f}));                   // content + padding
    CHECK(geometry.bounds == (jewel::Rect{3.0f, 3.0f, 94.0f, 94.0f})); // slot minus margin
    CHECK(geometry.contentBounds == (jewel::Rect{8.0f, 8.0f, 84.0f, 84.0f}));
    CHECK(geometry.scrollExtent == (Size{84.0f, 84.0f}));
}

TEST_CASE("clipToBounds narrows the clip rectangle of the subtree", "[layout]") {
    Dispatcher dispatcher;
    Ref<Frame> root(new Frame(dispatcher));
    Ref<Stack> panel(new Stack(dispatcher));
    Ref<Leaf> leaf(new Leaf(dispatcher, Size{20.0f, 20.0f}));
    panel->add(leaf);
    root->add(panel);

    // Nodes are in preorder: root, panel, leaf.
    LayoutEngine engine;
    LayoutResult plain = engine.layout(*root, Size{100.0f, 80.0f});
    CHECK(plain.nodes()[1].clip == (jewel::Rect{0.0f, 0.0f, 100.0f, 80.0f}));

    panel->clipToBounds(true);
    LayoutResult clipped = engine.layout(*root, Size{100.0f, 80.0f});
    // The panel stretches, so its clip equals the viewport for now.
    CHECK(clipped.nodes()[1].clip == (jewel::Rect{0.0f, 0.0f, 100.0f, 80.0f}));
    CHECK(clipped.nodes()[2].clip == (jewel::Rect{0.0f, 0.0f, 100.0f, 80.0f}));

    // Now shrink the panel: the leaf inherits the smaller clip.
    panel->horizontalAlignment(HorizontalAlignment::Left)
        .verticalAlignment(VerticalAlignment::Top)
        .padding(Thickness::all(5.0f));
    LayoutResult shrunk = engine.layout(*root, Size{100.0f, 80.0f});
    const jewel::Rect panelBounds = shrunk.nodes()[1].bounds;
    CHECK(panelBounds.width == 30.0f); // leaf 20x20 plus 5 padding on each side
    CHECK(shrunk.nodes()[1].clip == panelBounds);
    CHECK(shrunk.nodes()[2].clip == panelBounds);
}

TEST_CASE("Invisible widgets take no space", "[layout]") {
    Dispatcher dispatcher;
    Ref<Frame> root(new Frame(dispatcher));
    Ref<Leaf> leaf(new Leaf(dispatcher, Size{40.0f, 20.0f}));
    root->add(leaf);

    LayoutEngine engine;
    engine.layout(*root, Size{100.0f, 100.0f});
    CHECK(leaf->desiredSize() == (Size{40.0f, 20.0f}));

    leaf->visible(false);
    const LayoutResult result = engine.layout(*root, Size{100.0f, 100.0f});
    CHECK(leaf->desiredSize() == (Size{}));
    CHECK(result.snapshot().nodes()[1].visible == false);
    CHECK(result.snapshot().nodes()[1].desiredSize == (Size{}));
}

TEST_CASE("Snapshots and results are readable from other threads", "[layout]") {
    Dispatcher dispatcher;
    Ref<Frame> root(new Frame(dispatcher));
    Ref<Stack> stack(new Stack(dispatcher));
    for (int index = 0; index < 8; ++index) {
        stack->add(Ref<Widget>(new Leaf(dispatcher, Size{10.0f + index, 5.0f})));
    }
    root->add(stack);

    LayoutEngine engine;
    const LayoutResult result = engine.layout(*root, Size{120.0f, 90.0f});
    const std::size_t nodes = result.nodes().size();
    REQUIRE(nodes > 1);
    const float expectedWidth = result.nodes()[1].bounds.width;

    std::vector<char> same(4, 0);
    std::vector<std::thread> workers;
    workers.reserve(same.size());
    for (std::size_t worker = 0; worker < same.size(); ++worker) {
        // A copy of the handle is all a worker needs: no widget is touched.
        workers.emplace_back([snapshotResult = result, &same, worker, nodes, expectedWidth] {
            bool ok = snapshotResult.snapshot().nodes().size() == nodes &&
                      snapshotResult.nodes().size() == nodes &&
                      snapshotResult.nodes()[1].bounds.width == expectedWidth &&
                      snapshotResult.size().height == 90.0f;
            for (const LayoutNode& node : snapshotResult.snapshot().nodes()) {
                ok = ok && node.type != jewel::TypeId{};
            }
            same[worker] = ok ? 1 : 0;
        });
    }
    for (std::thread& worker : workers) {
        worker.join();
    }
    CHECK(std::all_of(same.begin(), same.end(), [](char value) { return value != 0; }));
}
