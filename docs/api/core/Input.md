# 输入：从物理按键到控件事件

[设备、按键和修饰键](../../../include/jewel/core/input.hpp) · [路由与焦点](../../../include/jewel/ui/input.hpp) · [按钮](../controls/Button.md)

快捷键看 `KeyEventArgs`，编辑文字看 `TextInputEventArgs`，拖动看 `PointerEventArgs`。把按键码转成字符会绕过键盘布局、输入法和组合输入；把 `Down` 当作点击则会误触发已经取消的操作。

## 组合键：分别检查需要的每一位

`Modifier` 是位集合，`operator|` 合并标志。`hasModifier(set, mask)` 检查是否有**任一**重合位，因此 `hasModifier(m, Control | Shift)` 不要求两个键同时按下。无修饰键用 `m == Modifier::None` 判断。注意 `CapsLock` 也是一个标志。

```cpp
#include <jewel/ui/input.hpp>
#include <cassert>

bool isSaveAs(const jewel::KeyEventArgs& e) {
    using namespace jewel;
    return !e.handled && e.phase == RoutingPhase::Target &&
           e.action == KeyAction::Down && !e.repeat && e.code == KeyCode::S &&
           hasModifier(e.modifiers, Modifier::Control) &&
           hasModifier(e.modifiers, Modifier::Shift) &&
           !hasModifier(e.modifiers, Modifier::Alt | Modifier::Windows);
}

void checkShortcut() {
    jewel::KeyEventArgs e;
    e.code = jewel::KeyCode::S;
    e.modifiers = jewel::Modifier::Control;
    assert(!isSaveAs(e));
    e.modifiers = e.modifiers | jewel::Modifier::Shift;
    assert(isSaveAs(e));
    e.repeat = true;
    assert(!isSaveAs(e));
}
```

这个判定只用于目标控件；若希望父容器统一处理子控件未消费的快捷键，改在 `Bubble` 阶段判断。真正执行命令后再设置 `args.handled = true`，避免抢走子控件的正常输入。

## 指针生命周期

| 输入 | 关注字段 | 控件通常需要做什么 |
| --- | --- | --- |
| `Enter`、`Leave` | `device`、`position` | 更新悬停视觉。移出并不等于取消拖动 |
| `Down` | `button`、`pointerId` | 确认主按钮或触点，再记录起点。鼠标的 `pointerId` 是 0，触摸和笔有独立标识 |
| `Move` | `position`、`windowPosition` | 前者是当前处理控件的局部 DIP，后者是沿路由不变的窗口 DIP。移动期间 `button` 可能为 `None` |
| `Up` | 释放位置、先前按下状态 | 正常结束，只有满足业务条件时才提交。不要把外部传来的孤立抬起当成点击 |
| `Cancel` | 当前拖动或按下状态 | 释放暂存状态、撤回预览，不提交点击，也不再等待 `Up` |
| `Wheel` | `wheelDelta` | 数值是滚轮格数，背离用户为正，不是 DIP。不能继续滚动时考虑留给父容器 |

## InputRouter 与 FocusManager

进阶阅读：[路由阶段与指针捕获](../ui/InputRouter.md) · [焦点链与恢复](../ui/FocusManager.md) · [无窗口交互测试](../guides/ui-tree.md)

窗口通常已经持有路由器。独立宿主可用 `InputRouter(Widget& root)`，根节点必须比路由器活得更久。仅在 UI 线程操作。事件按 `Capture` → `Target` → `Bubble` 路由，`source` 始终指原目标，`target` 随处理节点变化。**捕获阶段和指针捕获不是同一件事。**

- `pointerDown` 命中后建立指针捕获；`pointerMove`、`pointerUp` 在移出控件后仍可送给捕获者。`pointerLeave()` 仅在没有捕获时清除悬停；捕获期间它不改变状态。`pointerCancel(...)` 取消按下并清除捕获与悬停。窗口失活时使用 `reset()`。
- `capture(widget)` 指定捕获对象，`releaseCapture(widget)` 只释放匹配的持有者。`captured()`、`hovered()` 均可能为空，不能跨节点回收保留裸指针。
- `focus()` 返回本树的焦点管理器。`tabChain()` 收集可见、启用且可聚焦的节点，按 `tabIndex` 稳定排序。`focus(widget)` 对不可聚焦或不在本树中的节点返回假。`focusNext()`、`focusPrevious()` 在链为空时返回假，`clear()` 清除焦点。
- `keyDown`、`keyUp` 处理物理按键；未消费的 Tab 可触发焦点导航，Esc 可取消捕获。`textComposition` 只更新输入法预览，空串表示结束或取消组合；`textInput` 才提交最终文字。事件中的 UTF-8 字符串视图只在处理期间有效。
