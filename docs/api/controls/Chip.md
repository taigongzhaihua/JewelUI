# Chip：紧凑标签与过滤选择

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/chip.hpp) · [Button](Button.md) · [ToggleButton / ToggleSwitch](ToggleControls.md)

`jewel::Chip` 是 Button 的紧凑标签外观。它是否保存选择状态取决于 `variant()`：默认 `"assist"` 是一次性动作；`"filter"` 是可切换过滤项。与普通 ToggleButton 不同，Chip 的可切换语义由 `"filter"` 样式名启用。

```cpp
#include <jewel/ui/controls/chip.hpp>
#include <cassert>

void configureFilters() {
    jewel::Chip archived("已归档");
    archived.variant("filter");
    int changes = 0;
    archived.onToggled([&](bool selected) {
        ++changes;
        assert(selected);
    });

    archived.checked(true);
    assert(archived.checked());
    assert(changes == 0);
}
```

## 两种行为模式

| `variant()` | 点击、空格或 Enter | 选择状态 |
| --- | --- | --- |
| 空字符串、默认 `"assist"` 或未识别名称 | 运行继承的点击回调 | 不因用户激活而切换 |
| `"filter"` | 先切换状态并调用 `onToggled(bool)`，再运行点击回调 | 表示过滤项是否启用 |

`checked(bool)`、`IsCheckedProperty` 和绑定写入都只是程序化同步，不调用 `onToggled`。`toggle()` 是显式的程序化激活，会翻转状态并调用回调；默认 assist 样式虽可读取这个值，但设计包不会把它绘制为选择态，因此需要实际筛选选择时应设置 `"filter"`。

`onToggled` 与继承的 `onClick` 是两个不同通知：filter 芯片点击时先改状态并通知切换，再进入 Button 的点击流程；点击处理器观察到的是新状态。处理器 setter 替换已有处理器，传空函数清除。

## 焦点、测量与样式

芯片继承 Button 的文字、内容、焦点和禁用语义。指针按下不自动取得键盘焦点；获得焦点后空格和 Enter 可激活。勾选会增加对勾并改变期望宽度，因此选择变化和属性键写入会触发重新测量。

外观变体名称由设计包解释；只有 `"filter"` 这一行为名称由 Chip 本身识别。控件、属性写入与回调仅限 UI 线程使用，实例通常由 `Ref<T>` 或父控件持有。
