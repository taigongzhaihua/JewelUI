# Grid 与 GridLength：按行列分配空间

[公开声明](../../../include/jewel/ui/controls/grid.hpp) · [Panel](../ui/Panel.md) · [布局算法](../ui/LayoutEngine.md)

`jewel::Grid` 的 `rows` 和 `columns` 分别接受一组 `GridLength`。行列从 0 开始，默认位置 `(0, 0)`，跨度为 1。没有指定位置的多个子项会叠在一起，而不会自动流到下一格。

| 轨道定义 | 有限空间中的行为 | 适合场景 |
| --- | --- | --- |
| `GridLength::pixels(80)` | 固定 80 **DIP**，不是物理像素 | 图标栏、固定边栏 |
| `GridLength::automatic()` | 依据子项内容需求取最大值 | 随文字变化的标签 |
| `GridLength::star(weight)` | 扣除固定、自动轨道和间距后，按权重分余量；默认权重 1 | 表单输入区、比例分栏 |

## 验证 1:2 分栏

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/grid.hpp>
#include <jewel/ui/layout.hpp>
#include <cassert>

void checkGrid() {
    using namespace jewel;
    Dispatcher ui;
    Ref<Grid> grid(new Grid(ui));
    grid->columns({GridLength::pixels(80), GridLength::star(), GridLength::star(2)})
        .rows({GridLength::star()}).columnSpacing(10);
    Ref<Widget> field(new Widget(ui)), action(new Widget(ui));
    Grid::column(*field, 1);
    Grid::column(*action, 2);
    grid->addAll({field, action});
    LayoutEngine engine;
    engine.layout(*grid, {400, 48});
    assert(field->layoutBounds().x == 90 && field->layoutBounds().width == 100);
    assert(action->layoutBounds().x == 200 && action->layoutBounds().width == 200);
    Grid::columnSpan(*field, 2);
    action->visible(false);
    engine.layout(*grid, {400, 48});
    assert(field->layoutBounds().width == 310);
}
```

总宽 400，减固定列 80、两个间距 20，余量 300，所以后两列分别为 100、200。跨两列后，字段还获得中间的 10，宽度为 310。`columnSpacing` 和 `rowSpacing` 只控制轨道之间的间距。

## 声明式与实例式定位

声明时用 `Grid::cell(element, row, column, rowSpan, columnSpan)`，前两个位置参数是**先行后列**，后两个跨度都可省略。它返回带附加属性的新 [Element](../ui/Element.md)，不是修改原元素。实例上使用 `Grid::row(*child, index)` 等静态 setter；省略第二个参数可读取。位置保存在子项上，挪到另一个网格时应重新核对。

负下标会被限制为 0，跨度至少为 1。越过显式定义的行列会补自动轨道；不要直接用数据库主键作下标。跨轨道项的内容需求会先按跨度分摊，再参与各轨道的最大值比较，并非把需求全部给起始轨道。

星号轨道应使用正权重。有限空间不足时余量按 0 处理；无界测量时星号按内容需求回退，例如放在 `Row` 的横向主轴内。排列会按最终内容盒重新计算星号份额，所以测量时的请求宽度和实际宽度可以不同。
