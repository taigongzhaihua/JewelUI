# List：数据源之上的选择和行激活

[公开声明](../../../include/jewel/ui/controls/list.hpp) · [数据源与虚拟化](../../../include/jewel/ui/controls/repeat.hpp) · [控件示例](../controls.md)

`List` 是 `Repeat` 加上行选择、激活和方向键漫游。需要选择业务记录时选择 `List`；只要重复显示数据而不选中，就用 `Repeat`。单行的结构、选中视觉、自定义正文和分隔线详见 [ListItem](ListItem.md)。

## 小型静态列表

```cpp
#include <jewel/ui/controls/list.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <cassert>
#include <vector>

void checkList() {
    using namespace jewel;
    std::vector<std::size_t> opened;
    List list;
    list.source(rowsSource({Element(ListItem("设置")),
                           Element(ListItem("导入")),
                           Element(ListItem("关于"))}))
        .selectionMode(SelectionMode::Multiple)
        .selectedIndices({2, 0, 2})
        .onActivated([&](std::size_t index) { opened.push_back(index); });
    assert((list.selectedIndices() == std::vector<std::size_t>{0, 2}));
    list.activate(1);
    assert((list.selectedIndices() == std::vector<std::size_t>{0, 1, 2}));
    assert(opened == std::vector<std::size_t>{1});
    list.activate(0);
    assert((list.selectedIndices() == std::vector<std::size_t>{1, 2}));
    list.selectionMode(SelectionMode::Single);
    assert((list.selectedIndices() == std::vector<std::size_t>{1}));
}
```

`selectedIndices` 会排序并去重，但不会按当前 `ItemsSource::count()` 裁掉越界下标；动态删除数据后，应由页面按业务 ID 重新计算选择。切到 `None` 会清空选择，切到 `Single` 且已有多选时保留最小（原升序集合首个）下标。`selectedIndex()` 只在恰好选中一项时返回其值，否则为 `-1`。多选模式下激活一行会切换那一行的选中状态；激活回调仍会收到该行。

## 自定义数据行

`rowsSource({...})` 复制一组固定 `Element`，没有结构变化订阅。动态数据用 `itemsSource(ObservableCollection<T>&, factory)`：工厂拿到元素副本和**当前数据下标**，每次请求构建对应窗口中的行。集合必须比数据源以及列表活得久。

行推荐使用精确的 [ListItem](ListItem.md) 元素类型，以获得自动注入的选中态、行分隔线和激活命令。非 `ListItem` 行（包括派生类型）会自动包进整行正文模式，装饰作用于外层 `ListItem`。

开启选择或设置 `onActivated` 时，列表接管行的激活命令。选择模式为 `None` 且没有激活处理器时，行保留自己的命令；此时移除已有的激活处理器也会在下次协调时恢复行命令。需要按下标处理动作时，建议用 `onActivated(index)` 集中处理，避免每行闭包捕获过期下标。

## 虚拟化的前提与焦点

`itemsLayout(Auto)` 默认按实际条件解析：要在 `ScrollViewer` 可见视口中，并给出大于 0 的 `itemExtent`，才能只生成可见窗口。`Virtual` 也需要这两项条件；`Stack` 和 `Wrap` 会实例化所有项。虚拟行的 `itemExtent` 是起始位置间距，不是高度上限：实际行高超过它会与下一行重叠。行高不固定时关闭虚拟化或换用别的交互结构。

`overscan(n)` 为视口上下各多保留 n 项，默认 2，不是数据量上限。检查 `realizedFirst()` / `realizedLast()` 时，上界不包含在内；非虚拟布局的窗口覆盖全部行。

列表仅在焦点已位于列表内部时，才用上下键、Home/End 在可见、启用、可聚焦的行之间移动。移动到边缘而无法继续时事件继续冒泡，外层滚动容器可以接手。若页面根据业务对象重排或虚拟化回收行，不要保存 `ListItem*` 作为数据身份。
