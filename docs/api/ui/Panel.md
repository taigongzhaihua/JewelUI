# Panel：维护多子节点的父子关系

[Widget](Widget.md) → `Panel` · [公开声明](../../../include/jewel/ui/panel.hpp) · [布局容器测试](../../../tests/unit/ui/layout_controls_tests.cpp)

`jewel::Panel` 管理有序的实例列表，具体布局由 [Row、Column、Stack](../controls/Stack.md) 或 [Grid](../controls/Grid.md) 完成。它不是 `Control`，不能通过 `tabIndex` 将普通面板变成 Tab 停靠点。

| 接口 | 对现有列表的影响 | 返回值 |
| --- | --- | --- |
| `add(Ref<Widget>)` | 追加一个实例 | `Panel&` |
| `addAll(std::vector<Ref<Widget>>)` | 按传入顺序追加，保留原项 | `Panel&` |
| `setChildren(std::vector<Ref<Widget>>)` | 整体替换并重建父链接 | `void` |
| `removeAll()` | 清空实例列表，解除父链接 | `void` |
| `childCount()`、`childAt(i)` | 只读，索引从 0 开始 | 项数、强引用；越界返回空引用 |

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <cassert>

void checkPanel() {
    using namespace jewel;
    Dispatcher ui;
    Ref<Column> root(new Column(ui));
    Ref<Widget> a(new Widget(ui)), b(new Widget(ui));
    root->add(a).addAll({b});
    assert(root->childCount() == 2 && !root->childAt(2));
    auto retained = root->childAt(0);
    root->setChildren({b});
    assert(!retained->parent() && b->parent() == root.get());
    root->removeAll();
    assert(!b->parent() && root->childCount() == 0);
}
```

## 约束与代价

传入非空、属于同一 UI 线程的实例。不要重复加入同一节点、形成祖先环或把一个节点同时放入两个面板。当前 `setChildren` 会直接写入每个节点的父指针，不会从原容器里自动移走它。跨面板移动时，先保存 `Ref`，再从原列表移除，最后加入新容器。

每次 `add` 都要复制已有引用列表并再次设置父链接。一次增加大量项时，先构造向量，再一次 `addAll` 或 `setChildren`。列表改变会请求测量；`children()` 返回的旧视图不应继续使用。保留的 `Ref` 可以让节点在脱离父节点后继续存活，但不保证它仍有窗口或焦点。

若使用 `Row().children({…})`，传入的是 [Element](Element.md)，不是上述实例列表。不要在协调器管理的同一组子项上同时维护两份顺序，否则下一次重建可能覆盖手工调整。
