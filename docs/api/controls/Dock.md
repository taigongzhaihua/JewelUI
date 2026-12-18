# Dock：按顺序吸附边缘

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/dock.hpp) · [布局测试](../../../tests/unit/ui/layout_controls_tests.cpp)

`jewel::Dock` 按子元素顺序从内容区取走边缘条带。每个子元素用 `DockSide` 选择左、上、右、下或剩余填充区域；方向由 `Dock::dock(Element, side)` 附加到声明，也可在实例上用 `Dock::side(Widget&, side)` 设置。

```cpp
#include <jewel/ui/controls/dock.hpp>
#include <jewel/ui/controls/text_block.hpp>

jewel::Element shell() {
    using namespace jewel;
    return Dock().children({
        Dock::dock(Element(TextBlock("工具栏")), DockSide::Top),
        Dock::dock(Element(TextBlock("状态栏")), DockSide::Bottom),
        Dock::dock(Element(TextBlock("正文")), DockSide::Fill)
    });
}
```

## 条带和顺序

| 边 | 子元素获得的槽位 |
| --- | --- |
| `Left` | 当前剩余区域左侧，宽度取子元素测量外宽 |
| `Right` | 当前剩余区域右侧，宽度取外宽并限制在可用宽度内 |
| `Top` | 当前剩余区域顶部，高度取子元素测量外高 |
| `Bottom` | 当前剩余区域底部，高度取外高并限制在可用高度内 |
| `Fill` | 当前剩余矩形，不再按子元素自然尺寸缩小 |

未声明附加边时默认为 `Left`。每处理一个边缘项，剩余矩形就缩小；因此后续的边缘项只会占用先前条带留下的区域。例如左侧栏在先、顶部栏在后时，顶部栏不会覆盖左侧栏。

让 `Fill` 项排在所有边缘项之后，并通常只放一个：`Fill` 不会消耗剩余矩形，多个 `Fill` 会叠在同一剩余区域；放在边缘项之前的 `Fill` 也不会因后续条带而自动收缩。需要多个内容并列时，在 Fill 区域中再嵌套 [Grid](Grid.md) 或 [Stack](Stack.md)。

测量按同一子元素顺序进行，并基于剩余宽高约束子项；条带尺寸由其外尺寸决定。面板只持有子元素列表，吸附边存于每个子元素的附加属性中。设置和布局均限 UI 线程。
