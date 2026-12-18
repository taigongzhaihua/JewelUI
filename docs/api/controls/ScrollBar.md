# ScrollBar：滑块与按视口翻页

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/scroll_bar.hpp) · [ScrollViewer](ScrollViewer.md) · [滚动测试](../../../tests/unit/ui/layout_controls_tests.cpp)

`jewel::ScrollBar` 只管理单轴数值、滑块几何和指针输入；它不知道滚动内容，也不会自行移动视口。宿主提供范围与视口长度，接收用户输入的值变化，并把实际夹取后的偏移写回滚动条。普通应用优先使用 [ScrollViewer](ScrollViewer.md)，它已完成这层同步。

```cpp
#include <jewel/ui/controls/scroll_bar.hpp>

void connectScrollBar(jewel::ScrollBar& bar) {
    using namespace jewel;
    bar.orientation(Orientation::Vertical)
        .minimum(0.0f)
        .maximum(900.0f)
        .viewportSize(300.0f);
    bar.onValueChanged([](float requestedOffset) {
        // 宿主将请求转换为正文偏移，并在布局更新后回写实际值。
        (void)requestedOffset;
    });

    bar.value(120.0f); // 宿主同步状态，不会再次调用 onValueChanged。
}
```

## 值域和滑块比例

`value`、`minimum`、`maximum` 使用与内容滚动位置相同的单位，通常是 DIP；`viewportSize` 是主轴上可见区域长度。滑块占轨道比例为 `viewportSize / (viewportSize + maximum - minimum)`。宿主通常将范围设为 `[0, 内容长度 - 视口长度]`，值设为当前偏移。默认方向是竖直，值域默认 `0..0`，视口长度默认 `0`。

保持 `maximum >= minimum`，并给 `viewportSize` 传非负、有限的视口长度。`value()`、范围和视口设置是宿主同步，不回调；值会夹在有效范围内。范围变更不通知宿主。`thickness()` 未显式设置时由设计包提供；显式非有限或负厚度会按 0 处理，厚度影响布局。`thumbBrush()` 为空时采用设计包默认画刷。

## 指针交互与回调

| 操作 | 效果 |
| --- | --- |
| 拖动滑块 | 按指针移动量线性更新 `value`，指针捕获期间继续跟随 |
| 点击滑块前后的轨道空白 | 按 `viewportSize` 向前或向后翻一页 |
| 取消拖动 | 停止捕获，保留取消时的值 |
| 宿主写回 `value()` | 更新滑块位置，不触发变化回调 |

`onValueChanged(float)` 仅报告指针拖动或轨道翻页造成的实际数值变化。ScrollBar 本身不实现键盘导航或视口滚动；若要组合独立滚动条，宿主必须负责同步范围、值和正文视口。回调 setter 替换旧处理器，传空函数清除。控件与回调仅限 UI 线程。
