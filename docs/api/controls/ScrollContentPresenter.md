# ScrollContentPresenter：自定义滚动模板的视口部件

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/scroll_content_presenter.hpp) · [ScrollViewer](ScrollViewer.md) · [布局快照](../ui/LayoutSnapshot.md)

`jewel::ScrollContentPresenter` 是滚动视口的底层内容承载件，也是滚动偏移的唯一持有者。它裁剪溢出内容、按偏移排列内容，并可选择立即或平滑移动。它不提供滚动条、滚轮和键盘交互；常规应用应使用 [ScrollViewer](ScrollViewer.md)。需要替换 ScrollViewer 模板时，应保留模板所需的内容部件，而不是额外再创建第二个独立偏移源。

```cpp
#include <jewel/ui/controls/scroll_content_presenter.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>

jewel::Ref<jewel::ScrollContentPresenter> makeViewport() {
    using namespace jewel;
    Ref<ScrollContentPresenter> presenter(new ScrollContentPresenter());
    presenter->content(Element(Column().children({
        Element(TextBlock("第一段")),
        Element(TextBlock("第二段")),
        Element(TextBlock("第三段"))
    })));
    presenter->verticalScrollable(true).horizontalScrollable(false);
    return presenter;
}
```

## 视口、范围和裁剪

Presenter 的自身边界就是视口，内容按 `-scrollOffset()` 位移；超出区域的绘制和命中都会被裁剪。`scrollExtent()` 是内容期望尺寸，`viewport()` 是完成排列后的可见尺寸，单位均为 DIP。布局完成前 `viewport()` 还没有有效值；滚动上限按各轴 `max(extent - viewport, 0)` 计算。

`scrollTo(Point)` 立即跳到夹取后的偏移，并停止当前偏移动画；`scrollBy(delta)` 在当前偏移上立即累加。`animateOffsetTo(Point)` 设置平滑滚动目标；`animateScrollBy(delta)` 将增量加到当前动画目标，适合连续输入。`isOffsetAnimating()` 查询是否仍在跟随，`stopOffsetAnimation()` 停在当前偏移而不回弹。

`scrollBy()` 不会改写正在播放的平滑目标；如果有动画正在运行，后续帧仍会继续跟随原目标。需要连续平滑响应时使用 `animateScrollBy()`；需要打断并立即定位时使用 `scrollTo()`。

动画需要已挂载的动画调度器和主题动效；控件未挂载或主题关闭动效时，平滑请求会立即落到目标。无论是否动画，偏移变化都会使内容重新排列，并通知后代视口发生变化，以支持虚拟化控件更新可见窗口。

## 滚动轴与无界布局

两个轴默认均可滚。将某轴设为不可滚后，该轴按视口约束测量内容，偏移固定为 0。`isScrollUnbounded()` 表示最近一次测量中可滚轴收到无界约束；常见于把滚动视口放进 Column/Row 的无界主轴。此时需要确保祖先提供实际视口尺寸，否则内容可能撑开容器而无法产生预期滚动。

作为自定义模板部件时，保留由宿主设置的内容关系和裁剪语义；自行创建多个 Presenter 会产生互不一致的滚动状态。Presenter、内容布局和偏移访问均限 UI 线程。
