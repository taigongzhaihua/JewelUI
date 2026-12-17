# InputRouter：事件经过哪些控件

[公开声明](../../../include/jewel/ui/input.hpp) · [按键和设备](../core/Input.md) · [输入测试](../../../tests/unit/ui/input_tests.cpp)

`jewel::InputRouter` 管理一棵树的悬停、指针捕获与[键盘焦点](FocusManager.md)。构造参数 `Widget& root` 是借用，根必须比路由器活得久。窗口已经管理自己的输入；单独构造路由器适合测试或自建宿主。在 UI 线程先对实例树完成[布局](LayoutEngine.md)，再传入窗口客户区 DIP 坐标。

## 两个不同的“捕获”

事件路由的 `RoutingPhase::Capture` 是**一次事件内**祖先先处理的阶段。指针捕获 `capture(widget)` 是**多次事件之间**保持移动和松开目标的状态。进入捕获阶段不等于成为指针捕获目标。

若点击路径为「根 → 卡片 → 按钮」，未被消费时按此顺序执行：

| 顺序 | `phase` | `target` | `source` |
| --- | --- | --- | --- |
| 1、2 | `Capture` | 根，再到卡片 | 按钮 |
| 3 | `Target` | 按钮 | 按钮 |
| 4、5 | `Bubble` | 卡片，再到根 | 按钮 |

祖先可能收到同一次事件两次。只处理自身直接输入时检查 `phase == RoutingPhase::Target`。设置 `handled = true` 会截断余下路径，但不能撤销按下前已经完成的聚焦和捕获。`windowPosition` 不变，`position` 则换算到当前处理节点的局部坐标，包含对渲染变换的逆变换。

## 取消一次尚未完成的按下

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/layout.hpp>
#include <cassert>

void checkRouter() {
    using namespace jewel;
    Dispatcher ui;
    int clicks = 0;
    Ref<Button> button(new Button(ui));
    button->onClick([&](const RoutedEventArgs&) { ++clicks; });
    LayoutEngine layout;
    layout.layout(*button, {120, 48});
    InputRouter router(*button);
    Point center{60, 24};
    router.pointerMove(center);
    assert(router.hovered() == button.get());
    router.pointerLeave();
    assert(!router.hovered());
    router.pointerDown(center);
    assert(router.isCaptured(*button));
    router.pointerLeave();
    assert(router.hovered() == button.get() && router.captured() == button.get());
    router.pointerCancel(center);
    assert(!router.hovered() && !router.captured());
    router.pointerUp(center);
    assert(!router.captured() && clicks == 0);
}
```

| 入口 | 对后续事件的影响 |
| --- | --- |
| `pointerDown(point, button, modifiers, device, pointerId)` | 默认鼠标左键、无修饰、编号 0。更新悬停，沿命中路径从内向外选择按下聚焦目标，然后捕获最深目标并派发按下 |
| `pointerMove`、`pointerUp` | 捕获存在时交给捕获目标，位置可以越界。无捕获的松开只更新悬停，不向落点补发一次松开 |
| `pointerLeave()` | 没有捕获时发送离开事件并清除悬停；有捕获时直接返回，不额外发送离开事件，也不清除悬停 |
| `pointerCancel(point, modifiers)` | 给捕获目标发送取消并清除悬停。自定义控件应清除拖动或按下态，不能提交动作 |
| `pointerWheel(point, delta, modifiers)` | 按当前位置重新命中；`delta` 是滚轮格数，背离用户为正，不是像素距离 |
| `reset()` | 取消捕获并清除悬停；若还要撤销键盘焦点，另行调用 `focus().clear()` |

`capture` 忽略树外对象；替换尚未结束的捕获会先取消旧目标。`releaseCapture(widget)` 只释放指定持有者，不等于发送取消。`captured()`、`hovered()` 返回借用指针，不应跨树更新保存。路由器只有一个当前捕获目标，不能把事件里的 `pointerId` 当成多条独立捕获通道。

## 按键与文本的差别

`keyDown` 和 `keyUp` 沿焦点路径路由，没有焦点时到根。`keyDown` 先检查处理器是否消费事件，再执行默认操作：Tab 或 Shift+Tab 调用焦点导航，**即使焦点链为空也返回真**；未被消费的 Escape 可以取消捕获，但仅做取消仍返回假。`keyUp` 不返回消费结果。

`textComposition` 是输入法预编辑串，`textInput` 是正式提交。它们只发给焦点节点，不沿祖先冒泡；没有焦点时丢弃。需要在回调结束后保留的 `std::string_view` 必须复制。不要同时把 `keyDown` 的文本和提交串都追加到编辑缓冲区。
