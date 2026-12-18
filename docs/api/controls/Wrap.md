# Wrap：按可用宽度流式折行

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/wrap.hpp) · [布局测试](../../../tests/unit/ui/layout_controls_tests.cpp) · [Repeat 长列表布局](List.md)

`jewel::Wrap` 从左到右排列子元素；当前行再放不下下一个子元素时开始新行。子项保持各自测得的外尺寸，不拉伸填满行。适合标签、紧凑操作按钮等有限数量的内容；长列表应优先采用 [Repeat](../../../include/jewel/ui/controls/repeat.hpp) 或 [List](List.md)，而不是一次实例化所有行的 Wrap。

```cpp
#include <jewel/ui/controls/chip.hpp>
#include <jewel/ui/controls/wrap.hpp>

jewel::Element filters() {
    using namespace jewel;
    return Wrap().spacing(8.0f).lineSpacing(6.0f).children({
        Element(Chip("未读").variant("filter")),
        Element(Chip("已标记").variant("filter")),
        Element(Chip("附件").variant("filter"))
    });
}
```

`spacing()` 是同一行相邻子项之间的水平间距，`lineSpacing()` 是相邻行之间的垂直间距；两者默认均为 `0 DIP`，负值会夹为 0。更新任一间距会触发重新测量。

换行依据内容盒的可用宽度和子元素外宽（包括 margin）：若加入下一个子项及所需间距会超过行宽，该项从新行起排。恰好放入时仍留在当前行。超宽子项若是新行的第一个元素，不会再被拆分或缩小，因此可能溢出。可用宽度无界时所有参与布局的子项会落在同一行。

每行高度取该行最高子项的外高，子项在各自槽位内按自身对齐方式排列。Wrap 不支持列间均分或复杂轨道约束；需要严格对齐使用 [Grid](Grid.md)。所有子元素按完整列表参与布局，Wrap 不提供虚拟化。
