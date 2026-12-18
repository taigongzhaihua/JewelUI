# Canvas：按 DIP 偏移定位子元素

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/canvas.hpp) · [Canvas 测试](../../../tests/unit/ui/layout_controls_tests.cpp) · [布局引擎](../ui/LayoutEngine.md)

`jewel::Canvas` 是绝对定位面板。它按子元素声明的 `left` / `top` 放置，保留子元素自己的测量尺寸，不会拉伸填满画布。适合标注图面、叠放少量浮动元素等需要明确坐标的场景；普通表单优先使用 [Grid](Grid.md)，不适合用 Canvas 代替响应式布局。

```cpp
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/canvas.hpp>

jewel::Element diagram() {
    using namespace jewel;
    return Canvas().children({
        Canvas::place(Element(Button("起点")), 12.0f, 8.0f),
        Canvas::place(Element(Button("终点")), 160.0f, 72.0f)
    });
}
```

`Canvas::place(Element, left, top)` 给声明添加附加布局值，适用于 `children({...})`；也可用 `Canvas::left(Widget&, value)` 和 `top(...)` 在运行时设置，读取时未设置的偏移为 `0`。这些偏移以 DIP 表示。

## 测量与边界

Canvas 的期望宽高分别取参与布局的子元素“偏移 + 外尺寸”的最大值。子元素外尺寸包含其 margin；未参与布局的子元素不计入。负偏移可以把子元素放到原点之前，但不会为左侧或上方的负坐标扩展画布的期望尺寸。

有限的可用尺寸用于测量子元素，但子元素最终仍按自己的测量外尺寸排列。Canvas 不因可用空间较大就把子项拉伸；超出画布的内容是否裁剪由祖先的裁剪策略决定。若内容应随窗口伸缩或自动换行，改用线性面板、[Grid](Grid.md) 或 [Wrap](Wrap.md)。

附加位置属于子元素自身的附加属性，声明式协调和运行时布局读取同一份值。Canvas、子控件与布局属性均在 UI 线程操作。
