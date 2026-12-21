# Divider：不参与命中的装饰分隔线

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/divider.hpp) · [Stack](Stack.md)

`jewel::Divider` 是不可聚焦、不可命中的装饰控件。默认水平；设 `vertical(true)` 后变为竖直。线的颜色、默认粗细和样式由设计包提供。

```cpp
#include <jewel/ui/controls/divider.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/text_block.hpp>

jewel::Element settingsGroup() {
    using namespace jewel;
    return Column().children({
        Element(TextBlock("账户")),
        Element(Divider().variant("inset")),
        Element(TextBlock("隐私"))
    });
}
```

## 尺寸与方向

分隔线沿延伸方向报告 `0` 的期望尺寸：横线在 `Column` 中由父布局决定横向长度，竖线在 `Row` 中由父布局决定纵向长度；另一个轴报告线宽。若要固定长度，给控件设置 `width()` / `height()` 或对齐约束。MD3 默认粗细为 `1 DIP`；`thickness(value)` 显式指定线宽，`0` 表示恢复设计令牌。

默认全宽样式（空、`"full"` 与未知样式名）会绘制到父控件的边缘，包括越过父内边距的部分；`variant("inset")` 让线落在父控件内容区内，即内缩到父内边距边界，不额外缩进。`inset(Thickness)` 显式设置两端内缩并叠加在样式之上；横线取 `left` / `right`，竖线取 `top` / `bottom`。调用 `inset(Thickness{})` 表示明确不额外内缩，与从未设置不同；`hasInset()` 可区分这两种状态。

方向、样式和线宽影响测量；显式内缩只改变绘制几何。Divider 不拦截指针，因此不要把它当作分组容器或可操作控件。控件属性更新仅限 UI 线程。
