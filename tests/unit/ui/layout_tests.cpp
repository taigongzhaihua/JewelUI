#include <jewel/ui/layout.hpp>
#include <jewel/ui/widget.hpp>

#include <catch_amalgamated.hpp>
#include <cstdint>
#include <thread>
#include <vector>

#include "support/ui_probes.hpp"
#include "ui/layout_data.hpp"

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

using Leaf = jewel::test::FixedSizeWidget;
using Stack = jewel::test::StackPanel;

// 共享的堆叠探针，但使用自己的标签，这样前序断言可以把根与嵌套的
// 堆叠面板区分开来。
class Frame : public Stack {
public:
    explicit Frame(Dispatcher& dispatcher) : Stack(dispatcher) {}

    static jewel::TypeId typeTag() noexcept { return typeIdOf<Frame>(); }

    jewel::TypeId typeId() const noexcept override { return typeTag(); }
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
    CHECK(result.size() == (Size{200.0f, 100.0f})); // 根被拉伸

    const std::span<const LayoutNode> nodes = result.snapshot().nodes();
    const std::span<const LayoutNodeResult> geometry = result.nodes();
    REQUIRE(nodes.size() == 4); // 根、first、stack、second
    CHECK(geometry.size() == nodes.size());
    CHECK(nodes[0].type == Frame::typeTag());
    CHECK(nodes[1].type == Leaf::typeTag());
    CHECK(nodes[2].type == Stack::typeTag());
    CHECK(nodes[3].type == Leaf::typeTag());

    // 子节点连续存放：根有两个，堆叠面板有一个。
    CHECK(nodes[0].firstChild == 1);
    CHECK(nodes[0].childCount == 2);
    CHECK(nodes[2].firstChild == 3);
    CHECK(nodes[2].childCount == 1);

    // 每个节点都得到它被排列到的那个槽位。
    for (const LayoutNodeResult& node : geometry) {
        CHECK(node.bounds == (jewel::Rect{0.0f, 0.0f, 200.0f, 100.0f}));
    }
    CHECK(engine.stats().nodes == 4);
    CHECK(engine.stats().passes == 1);
    CHECK(engine.stats().measured == 4); // 尚无缓存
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

TEST_CASE("Layout measures only current work after removing or replacing a tree", "[layout]") {
    Dispatcher dispatcher;
    Frame root(dispatcher);
    Ref<Leaf> child(new Leaf(dispatcher, Size{30.0f, 10.0f}));
    root.add(child);
    const Size size{100.0f, 60.0f};
    LayoutEngine engine;
    const LayoutResult first = engine.layout(root, size);
    root.removeAll();
    CHECK(runLayout(engine, root, size).measured == 1);
    CHECK(runLayout(engine, *child, size).measured == 0);
    REQUIRE(first.nodes().size() == 2);
    CHECK(first.snapshot().nodes()[1].desiredSize == (Size{30.0f, 10.0f}));
}

TEST_CASE("Window layout preserves geometry and propagates DPI to new children", "[layout]") {
    Dispatcher dispatcher;
    Frame root(dispatcher);
    const Size size{100.0f, 60.0f};
    jewel::detail::LayoutAccess::layoutInPlace(root, size, 1.5f);
    Ref<Leaf> leaf(new Leaf(dispatcher, Size{24.0f, 12.0f}));
    leaf->horizontalAlignment(HorizontalAlignment::Center);
    root.add(leaf);
    const auto stats = jewel::detail::LayoutAccess::layoutInPlace(root, size, 1.5f);
    CHECK(stats.measured == 2);
    CHECK(leaf->dpiScale() == 1.5f);
    const auto bounds = leaf->layoutBounds();
    CHECK(bounds == (jewel::Rect{38.0f, 0.0f, 24.0f, 60.0f}));
    LayoutEngine engine;
    const LayoutResult result = engine.layout(root, size, 1.5f);
    CHECK(engine.stats().measured == 0);
    CHECK(result.nodes()[1].bounds == bounds);
}

TEST_CASE("Nested layouts keep independent measurement counts", "[layout]") {
    class NestedRoot final : public Stack {
    public:
        explicit NestedRoot(Dispatcher& dispatcher)
            : Stack(dispatcher), inner(dispatcher, Size{24.0f, 12.0f}) {}
        LayoutEngine engine;
        Leaf inner;

    protected:
        Size measure(Size size) override {
            engine.layout(inner, size);
            return Stack::measure(size);
        }
    };
    Dispatcher dispatcher;
    NestedRoot root(dispatcher);
    LayoutEngine outer;
    outer.layout(root, Size{100.0f, 60.0f});
    CHECK(root.engine.stats().measured == 1);
    CHECK(outer.stats().measured == 1);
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
    // 只有测量通道变化：祖先保持自己的版本号，只被打上脏标记，
    // 正是这个标记让祖先自身的缓存探测失效。
    CHECK(leaf->measureVersion() == leafVersion + 1);
    CHECK(root->measureVersion() == rootVersion);

    const std::uint64_t leafMeasures = leaf->measureCount();
    const LayoutStats stats = runLayout(engine, *root, Size{100.0f, 60.0f});
    CHECK(stats.measured == 2); // 叶节点与包含它的框架
    CHECK(leaf->measureCount() == leafMeasures + 1);
    // 加上内边距后叶节点测得 38x18。
    CHECK(leaf->desiredSize() == (Size{38.0f, 18.0f}));
}

TEST_CASE("Alignment places a smaller widget inside its slot", "[layout]") {
    Dispatcher dispatcher;
    Ref<Frame> root(new Frame(dispatcher));
    Ref<Leaf> leaf(new Leaf(dispatcher, Size{40.0f, 20.0f}));
    root->add(leaf);

    LayoutEngine engine;
    engine.layout(*root, Size{100.0f, 100.0f});
    // 默认是 Stretch，会填满槽位。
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
    CHECK(node.desiredSize == (Size{50.0f, 30.0f}));                   // 内容加内边距
    CHECK(geometry.bounds == (jewel::Rect{3.0f, 3.0f, 94.0f, 94.0f})); // 槽位减去外边距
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

    // 节点按前序排列：根、面板、叶。
    LayoutEngine engine;
    LayoutResult plain = engine.layout(*root, Size{100.0f, 80.0f});
    CHECK(plain.nodes()[1].clip == (jewel::Rect{0.0f, 0.0f, 100.0f, 80.0f}));

    panel->clipToBounds(true);
    LayoutResult clipped = engine.layout(*root, Size{100.0f, 80.0f});
    // 面板此时被拉伸，因此它的裁剪区暂时等于视口。
    CHECK(clipped.nodes()[1].clip == (jewel::Rect{0.0f, 0.0f, 100.0f, 80.0f}));
    CHECK(clipped.nodes()[2].clip == (jewel::Rect{0.0f, 0.0f, 100.0f, 80.0f}));

    // 现在缩小面板：叶节点继承更小的裁剪区。
    panel->horizontalAlignment(HorizontalAlignment::Left)
        .verticalAlignment(VerticalAlignment::Top)
        .padding(Thickness::all(5.0f));
    LayoutResult shrunk = engine.layout(*root, Size{100.0f, 80.0f});
    const jewel::Rect panelBounds = shrunk.nodes()[1].bounds;
    CHECK(panelBounds.width == 30.0f); // 叶节点 20x20 加上两侧各 5 的内边距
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
    CHECK(result.snapshot().nodes()[1].visibility == jewel::Visibility::Collapsed);
    CHECK(result.snapshot().nodes()[1].desiredSize == (Size{}));
}

TEST_CASE("Hidden widgets keep their space and their slot", "[layout]") {
    Dispatcher dispatcher;
    Ref<Frame> root(new Frame(dispatcher));
    Ref<Leaf> first(new Leaf(dispatcher, Size{40.0f, 20.0f}));
    Ref<Leaf> second(new Leaf(dispatcher, Size{10.0f, 50.0f}));
    root->add(first);
    root->add(second);

    LayoutEngine engine;
    engine.layout(*root, Size{100.0f, 100.0f});
    const jewel::Rect secondBefore = second->layoutBounds();

    // 隐藏但保留位置：测量结果与兄弟的槽位都不动，只是不再绘制。
    const std::uint64_t measure = first->measureVersion();
    first->visibility(jewel::Visibility::Hidden);
    CHECK(second->layoutBounds() == secondBefore);
    const LayoutResult hidden = engine.layout(*root, Size{100.0f, 100.0f});
    CHECK(first->desiredSize() == (Size{40.0f, 20.0f}));
    CHECK(hidden.snapshot().nodes()[1].visibility == jewel::Visibility::Hidden);
    CHECK_FALSE(first->isVisible());
    CHECK(first->participatesInLayout());
    // Visible 与 Hidden 之间只走合成通道，不安排布局。
    CHECK(first->measureVersion() == measure);

    // 折叠才把空间还回去，并请求重新测量。
    first->visibility(jewel::Visibility::Collapsed);
    const LayoutResult collapsed = engine.layout(*root, Size{100.0f, 100.0f});
    CHECK(first->desiredSize() == (Size{}));
    CHECK(collapsed.snapshot().nodes()[1].desiredSize == (Size{}));
    CHECK(first->measureVersion() > measure);
    CHECK(second->layoutBounds() == secondBefore);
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
        // 工作线程只需复制句柄：不会触碰任何控件。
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
