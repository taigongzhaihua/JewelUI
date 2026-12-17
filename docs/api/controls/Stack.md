# Row、Column 与 Stack：顺序排列还是叠放

[公开声明](../../../include/jewel/ui/controls/stack.hpp) · [Panel](../ui/Panel.md) · [Grid](Grid.md)

`Row`、`Column` 派生自 `LinearPanel`，分别沿水平、垂直主轴顺序排列。`Stack` 直接派生自 `Panel`，把子项放进**同一内容盒**。纵向表单应该用 `Column`，不是 `Stack`。

| 类型 | 主轴测量 | 交叉轴或叠放规则 |
| --- | --- | --- |
| `Row` | 宽度无界，累加外宽与项间距 | 高度取最大外高，排列时给每项整个内容高度 |
| `Column` | 高度无界，累加外高与项间距 | 宽度取最大外宽，排列时给每项整个内容宽度 |
| `Stack` | 每项按相同内容约束测量 | 宽高分别取最大外尺寸，子项按各自对齐方式定位 |

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/layout.hpp>
#include <cassert>

void checkStack() {
    using namespace jewel;
    Dispatcher ui;
    Ref<Row> row(new Row(ui));
    Ref<Widget> left(new Widget(ui)), right(new Widget(ui));
    left->minWidth(40);
    right->minWidth(60);
    row->spacing(8).addAll({left, right});
    LayoutEngine engine;
    engine.layout(*row, {90, 30});
    assert(row->desiredSize().width == 108 && right->layoutBounds().x == 48);
    left->visibility(Visibility::Hidden);
    engine.layout(*row, {90, 30});
    assert(right->layoutBounds().x == 48);
    left->visible(false);
    engine.layout(*row, {90, 30});
    assert(right->layoutBounds().x == 0 && row->desiredSize().width == 60);
}
```

## 溢出与留白

`axis()` 返回构造时确定的方向。`spacing(float)` 以 DIP 为单位，默认 0，负数按 0 处理。布局中有 `n` 个参与者时只产生 `max(n - 1, 0)` 段间距。首尾留白用面板 `padding`，单项例外用子项 `margin`。`Hidden` 仍算参与者，`Collapsed` 不算。

示例请求宽度 108，父槽只有 90。`Row` 不会把两项按比例压缩，也不自动换行。要求均分剩余宽度改用星号网格；需要折行选择 `Wrap`；需要保持原宽且允许浏览全部内容，外层使用滚动容器。只打开 `clipToBounds` 只能裁剪，不能滚动。

用 `Stack` 叠放加载提示时，纯装饰层可设置 `hitTestVisible(false)`，让下方控件继续收到输入；若加载期间必须阻止操作，应同时考虑键盘焦点和 `enabled`，不能仅依赖视觉遮挡。
