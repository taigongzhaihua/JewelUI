# ToggleButton 与 ToggleSwitch：可保持的开关状态

[控件概览](../controls.md) · [ToggleButton 声明](../../../include/jewel/ui/controls/toggle_button.hpp) · [ToggleSwitch 声明](../../../include/jewel/ui/controls/toggle_switch.hpp) · [CheckBox](CheckBox.md)

`ToggleButton` 是保留按下状态的按钮，继承普通按钮的文字、内容、样式与点击回调；`ToggleSwitch` 是独立的开关控件。两者都只表示布尔状态。需要三态选择或显式标签行时，分别考虑 [CheckBox](CheckBox.md) 和 [RadioButton](RadioButton.md)。

```cpp
#include <jewel/ui/controls/toggle_button.hpp>
#include <jewel/ui/controls/toggle_switch.hpp>
#include <cassert>

void configureToggles() {
    jewel::ToggleButton pin("固定工具栏");
    jewel::ToggleSwitch notifications;
    int changes = 0;

    pin.checked(true);
    pin.onToggled([&](bool checked) {
        ++changes;
        assert(checked);
    });
    notifications.onToggled([&](bool checked) {
        ++changes;
        assert(checked);
    });

    assert(pin.checked());
    assert(!notifications.isChecked());
    assert(changes == 0);
}
```

## 同步状态与通知

| API | 读取 | 程序化写入 | 用户激活 |
| --- | --- | --- | --- |
| `ToggleButton` | `checked()` | `checked(bool)` / `IsCheckedProperty`，不回调 | `onToggled(bool)` 报告新值 |
| `ToggleSwitch` | `isChecked()` | `checked(bool)` / `CheckedProperty`，不回调 | `onToggled(bool)` 报告新值 |

两者默认均关闭。`toggle()` 是显式的程序化激活操作：翻转状态并调用 `onToggled`；它不同于状态 setter，因此同步模型时不要调用 `toggle()`。用户点击需要在控件内按下并在控件内抬起；获得焦点后，空格和 Enter 也可切换。禁用控件不会响应用户输入，但直接调用 `toggle()` 仍会改变状态并发出回调。

`ToggleButton::performClick()` 先翻转状态并调用 `onToggled`，随后执行继承的点击回调；因此点击处理器读取时已是新状态。`ToggleSwitch` 不继承按钮的 `onClick`，只提供 `onToggled`。两个回调 setter 都替换旧处理器，传空函数清除。

## 样式与生命周期

`ToggleButton` 继承 `Button::text()`、`variant()`、`TextProperty` 和 `VariantProperty`，同时可挂载自定义内容；选中状态使用自己的 `IsCheckedProperty`。`ToggleSwitch` 的尺寸、轨道、滑块、状态层和焦点指示交由当前设计包绘制，应用不应假设固定像素尺寸。

控件及其 setter、焦点和回调只在 UI 线程使用。实例由 `Ref<T>` 或父节点持有；回调在控件存活期间被持有，捕获所有者时需留意引用环。
