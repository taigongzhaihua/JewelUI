# LayoutSnapshot 与 LayoutResult：按索引追踪布局

[公开声明](../../../include/jewel/ui/layout.hpp) · [LayoutEngine](LayoutEngine.md) · [布局测试](../../../tests/unit/ui/layout_tests.cpp)

`LayoutSnapshot` 保存一趟布局的输入与期望尺寸，`LayoutResult` 保存对应的实际几何。两者默认构造时无效；先查 `isValid()`，再按索引读取 `nodes()`。结果持有对应快照，优先使用 `result.snapshot()`，不要拿上一趟结果去配引擎最新的 `snapshot()`。

## 同一个索引能读到什么

| 数据来源 | 字段 | 解释 |
| --- | --- | --- |
| `LayoutSnapshot` | `availableSize()`、`dpiScale()`、`themeVersion()` | 根约束与本趟环境 |
| `LayoutNode` | `type`、`visibility`、对齐方式、边距、最小与最大尺寸 | 当时的节点配置，不含可操作的 `Widget*` |
| `LayoutNode` | `availableSize`、`desiredSize` | 最近测量的约束和请求值。被容器跳过的折叠节点不能据此判断本趟是否测量 |
| `LayoutResult` | `size()` | 实际排列的根尺寸，可能小于可用尺寸 |
| `LayoutNodeResult` | `bounds`、`contentBounds` | 父坐标中的排列矩形及其扣除内边距后的矩形 |
| `LayoutNodeResult` | `clip`、`scrollExtent` | 布局阶段的裁剪记录与内容盒大小，不是屏幕像素范围或完整滚动文档尺寸 |

## 正确跳过一棵子树

根位于索引 0。假设根的第一个孩子有一个孙节点，第二个孩子是叶子，顺序就是「根、长子、孙节点、次子」。`firstChild + 1` 指向孙节点，不是次子。`childCount` 只统计直接孩子。以下函数返回当前子树之后的第一个索引。

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/layout.hpp>
#include <cassert>

std::size_t pastSubtree(std::span<const jewel::LayoutNode> nodes, std::size_t i) {
    auto next = i + 1;
    for (std::size_t c = 0; c < nodes[i].childCount; ++c)
        next = pastSubtree(nodes, next);
    return next;
}

void checkSnapshot() {
    using namespace jewel;
    Dispatcher ui;
    Ref<Row> root(new Row(ui));
    Ref<Column> first(new Column(ui));
    first->add(Ref<Widget>(new Widget(ui)));
    root->add(first).add(Ref<Widget>(new Widget(ui)));
    LayoutEngine engine;
    auto original = engine.layout(*root, {120, 40});
    auto snapshot = original.snapshot();
    auto nodes = snapshot.nodes();
    assert(nodes.size() == 4 && nodes[0].childCount == 2);
    auto second = pastSubtree(nodes, nodes[0].firstChild);
    assert(second == 3 && pastSubtree(nodes, 0) == nodes.size());
    engine.layout(*root, {200, 40});
    assert(original.nodes()[0].bounds.width == 120);
}
```

## 跨线程读取

`nodes()` 返回 `std::span`，本身不拥有数据。把 `LayoutResult` 或 `LayoutSnapshot` **按值**传到后台，再从副本取视图。原树变化或引擎开始下一趟不会改变已有结果。索引只在该趟内有效；新增、移动子树都会改变后续索引。不要在工作线程通过类型或旧索引回查活控件。
