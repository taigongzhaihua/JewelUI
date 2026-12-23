# Card：带设计包外观的内容卡片

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/card.hpp) · [Border](Border.md) · [MD3 样式实现](../../../src/style/md3/visuals/card_visual.cpp)

`jewel::Card` 是纯内容容器：不响应指针、不参与 Tab 焦点，交互由内部控件负责。默认内边距为四边各 `16 DIP`。外观由当前设计包决定，MD3 提供填充、抬升和描边三种样式。

```cpp
#include <jewel/ui/controls/card.hpp>
#include <jewel/ui/controls/text_block.hpp>

jewel::Element summaryCard() {
    using namespace jewel;
    return Card(Element(TextBlock("本周摘要")))
        .variant("outlined")
        .padding(Thickness{20.0f, 16.0f, 20.0f, 16.0f});
}
```

MD3 中，`variant("filled")`、空字符串和未知名称均采用默认填充样式；`"elevated"` 使用较低层级表面并绘制阴影；`"outlined"` 使用表面填充和 `outline-variant` 描边。其他设计包可定义不同名称和行为，应用若要跨设计包复用，应避免把 MD3 名称当作全局标准。

卡片的内边距通过继承的 `padding()` 设置，可绑定。`variant()` 及 `VariantProperty` 使用设计包样式名；由于样式可能影响布局，变更会重新测量。卡片没有自有最小尺寸，期望尺寸来自内容、内边距和当前设计包的测量规则。

卡片不替内部元素处理命令、焦点或状态。要对点击区域提供交互语义，应把按钮放在卡片内容中，或在外围使用明确的按钮控件，而不是把卡片本身当成按钮。
