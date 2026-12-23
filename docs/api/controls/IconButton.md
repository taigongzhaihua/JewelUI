# IconButton：图标动作与可选中形态

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/icon_button.hpp) · [Button](Button.md) · [SVG 图像](VectorImage.md)

`jewel::IconButton` 是内容为图标的按钮，默认是普通动作按钮：点击、空格或 Enter 只执行动作，不改变选中状态。设置 `toggleable(true)` 后成为可选中形态，用户操作先翻转 `checked()` 与调用 `onToggled(bool)`，再执行点击。它继承 Button 的键盘激活、焦点、禁用、外观变体和命令；图标通常是 `VectorImage`，但内容槽接受任意 `Element`。

```cpp
#include <jewel/graphics/svg_document.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <utility>

jewel::Element makePinButton(jewel::SvgDocument pinIcon) {
    using namespace jewel;
    IconButton button;
    button.variant("outlined");
    button.toggleable(true);
    button.content(Element(VectorImage(std::move(pinIcon))));
    button.onToggled([](bool pinned) {
        // 更新固定状态
        (void)pinned;
    });
    button.onClick([](const RoutedEventArgs&) {
        // 执行额外点击行为
    });
    return Element(button);
}
```

此示例假定 `pinIcon` 已通过 `SvgDocument::parse()` 成功解析。MD3 下，24 DIP 图标和 8 DIP 内边距构成约 40 DIP 方形按钮；更大的图标会增大按钮尺寸。图标按自身测量尺寸在按钮内容槽居中，不会被强行放大填满。

## 变体与状态

| `variant()` | 未选中 | 选中 |
| --- | --- | --- |
| `"standard"`、空值或未识别名称 | 无容器，图标使用次级表面文字色 | 图标切换为主色 |
| `"filled"` | 高层表面容器、主色图标 | 主色容器、反色图标 |
| `"tonal"` | 次级容器、次级容器文字色 | 次级色容器、反色图标 |
| `"outlined"` | 透明容器、1 DIP 轮廓 | 反色表面容器和图标，移除轮廓 |

名称由设计包解释；上表是 MD3 行为。`toggleable()` 默认 `false`，写入 `ToggleableProperty` 可声明可选中形态。可选中形态下，点击、空格或 Enter 会先翻转状态，再执行继承的 `onClick`；因此同时设置 `onToggled` 和 `onClick` 时，点击处理器读取到的是新状态。`performClick()` 走同一顺序，禁用时不执行。动作形态下用户操作只执行 `onClick` 与命令，`checked()` 不变。

`checked(bool)`、`IsCheckedProperty` 和绑定写入只同步状态（动作形态可用于由外部模型驱动的选中外观），不调用 `onToggled`。直接调用 `toggle()` 则是显式程序化切换，会翻转并调用回调，即使按钮当前禁用；`onToggled` setter 替换旧处理器，传空函数清除。

通过声明式 `OnCommand << action` 设置的命令接到点击：可选中形态先切换再执行命令，动作形态直接执行命令。

## 图标颜色与输入

当内容子元素是 `VectorImage` 时，IconButton 会将当前状态对应的图标色写入其调色板 `currentColor`；禁用颜色也会同步处理。SVG 使用 `fill="currentColor"` 或 `stroke="currentColor"` 即可跟随状态。写死的 SVG 颜色不受调色板影响；`tint()` 不会被按钮改写。其他类型内容不会自动换色。

焦点和命中归 IconButton 本身：内部图标不成为独立 Tab 停靠点，也不截获按钮点击。指针按下不自动取得焦点；按钮焦点通过 Tab 或程序化焦点管理获得。状态更新和回调仅限 UI 线程。
