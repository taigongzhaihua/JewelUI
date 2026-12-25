# Card：带设计包外观的内容卡片

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/card.hpp) · [Border](Border.md) · [MD3 样式实现](../../../src/style/md3/visuals/card_visual.cpp)

`jewel::Card` 默认是纯内容容器：不响应指针、不参与 Tab 焦点，交互由内部控件负责。默认内边距为四边各 `16 DIP`。外观由当前设计包决定，MD3 提供填充、抬升和描边三种样式。设置非空点击回调或命令，或显式写入 `InteractiveProperty` 后，卡片自动进入可交互模式。

```cpp
#include <jewel/ui/controls/card.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/properties.hpp>

jewel::Element summaryCard() {
    using namespace jewel;
    return Card() | properties::Variant << "outlined"
        | properties::Padding << Thickness{20.0f, 16.0f, 20.0f, 16.0f}
        | properties::Content << TextBlock("本周摘要");
}
```

MD3 中，`variant("filled")`、空字符串和未知名称均采用默认填充样式；`"elevated"` 使用较低层级表面并绘制阴影；`"outlined"` 使用表面填充和 `outline-variant` 描边。Everyday 中，`outlined`（默认）、`filled`、`raised` 均使用真实的页内亚克力表面（背景模糊 + 细噪点半透明色调），`outlined` 与 `raised` 带贴近背景色的 0.75 DIP 低对比细边框，`raised` 另加一层中性阴影；高对比度或显式背景覆盖退回纯色。其他设计包可定义不同名称和行为，应用若要跨设计包复用，应避免把 MD3 名称当作全局标准。

卡片的内边距通过继承的 `PaddingProperty` 设置，可绑定。`VariantProperty` 使用设计包样式名；由于样式可能影响布局，变更会重新测量。卡片没有自有最小尺寸，期望尺寸来自内容、内边距和当前设计包的测量规则。

## 可交互模式

- 默认 `interactive = false`：不可聚焦、不进入 Tab 链，也不处理指针或键盘。
- `onClick(handler)` 传入非空回调，或通过 `OnCommand` / `applyCommand()` 设置非空命令时，自动打开可交互状态并进入 Tab 链；`interactive(false)` 可以再显式关闭。`performClick()` 触发一次点击，指针抬起、空格/回车与它走同一条路径。
- 交互状态下，外观实现响应悬停、按下、焦点与禁用状态：Everyday 叠加中性状态层、水波纹与 `Primary` 焦点环，MD3 使用其状态层与焦点环；禁用时不响应输入并清掉按压态。
- 交互状态通过 `CardView::interactive/enabled/hovered/pressed/focused` 交给设计包，`CardVisual::surface()` 同时提供圆角命中形状，圆角之外不会吃掉指针事件。

```cpp
jewel::Element actionCard() {
    using namespace jewel;
    return Card() | properties::Variant << "filled"
        | properties::OnCommand << [] { /* 打开详情 */ }
        | properties::Content << TextBlock("打开详情");
}
```

没有动作的卡片仍不应被当作按钮使用；若只需要局部交互，把按钮放在内容里，或只对整张卡片设置动作。
