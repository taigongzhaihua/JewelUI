# ScrollViewer：把较大内容放进有限视口

[公开声明](../../../include/jewel/ui/controls/scroll_viewer.hpp) · [List 虚拟化](List.md) · [布局结果](../ui/LayoutSnapshot.md)

`jewel::ScrollViewer` 是内容宿主。它管理裁剪视口、内容偏移、两根滚动条及键盘滚动；滚动位置的唯一真源在模板的 `ScrollContentPresenter`。多数页面只需 `.content(element)`，不应再手动把同一内容塞入 `children()`。

```cpp
#include <jewel/core/dispatcher.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/repeat.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/properties.hpp>
#include <cassert>
#include <string>

void configureLongList(jewel::ScrollViewer& viewer,
                       jewel::ObservableCollection<int>& rows) {
    using namespace jewel;
    auto source = itemsSource(rows, [](int id, std::size_t) {
        return ListItem("记录 " + std::to_string(id)) | properties::Key << std::to_string(id);
    });
    auto body = Element(Repeat().source(std::move(source))
                            .itemExtent(56.0f).overscan(3));
    viewer.verticalScrollBarVisibility(ScrollBarVisibility::Auto)
          .horizontalScrollBarVisibility(ScrollBarVisibility::Disabled)
          .smoothScrolling(true)
          .content(std::move(body));
}

void checkOffset(jewel::ScrollViewer& viewer) {
    viewer.scrollBy({0, 96});
    auto offset = viewer.scrollOffset();
    assert(offset.x == 0 && offset.y >= 0);
    viewer.scrollTo({0, -50});
    assert(viewer.scrollOffset().y == 0);
}

void checkScrollViewer() {
    jewel::Dispatcher ui;
    jewel::ObservableCollection<int> rows;
    rows.add(1);
    jewel::ScrollViewer viewer(ui);
    configureLongList(viewer, rows);
    viewer.scrollTo({0, -50});
    assert(viewer.scrollOffset().y == 0);
}
```

该示例展示数据与列表内容接线；调用 `checkOffset` 时应已在有界父槽中完成一次布局，以建立真实视口和滚动范围。未测量或没有溢出内容时，偏移会被夹回 0。

## 轴选项与偏移

| 可见性 | 允许滚动 | 条的呈现 |
| --- | --- | --- |
| `Disabled` | 不允许；该轴内容按视口测量 | 不显示 |
| `Hidden` | 允许 | 不显示 |
| `Auto` | 允许 | 仅有溢出时显示 |
| `Visible` | 允许 | 始终显示；厚度为 0 时滑块仍隐藏 |

`scrollTo(Point)` 将绝对偏移夹在 `0…max(extent - viewport, 0)`，并立即落位。`scrollBy(delta)` 从当前偏移累加；二者坐标和增量均为内容左上角原点的 DIP。读取 `scrollExtent()` 和 `viewport()` 也以 DIP 计且不包含滚动条。

改变 `verticalScrollBarVisibility`、`horizontalScrollBarVisibility` 可能影响视口，触发重新测量。`scrollBarThickness` 的负数和非有限值按 0 处理；没有显式设置时由设计包提供。滑块颜色由 `scrollBarBrush` 控制。

## 输入与平滑滚动

滚轮默认向下滚 48 DIP 每格，带 Shift 横向滚；可用滚轮方向按内容滚动。方向键每次 16 DIP，PageUp/PageDown 使用视口高度，Home 回到纵向起点，End 到纵向末尾。没有实际偏移变化时滚动事件不标记为已处理，所以外层滚动容器仍能接收它。

`smoothScrolling(true)` 默认开启：滚轮、方向键和轨道翻页向目标偏移缓动。直接 `scrollTo` 和拖动滑块保持一比一即时响应。主题禁用动效时平滑滚动自然退化为立即跳转。

内部内容大小变化或偏移变化时，`onScrollChanged(previous, current)` 为子类刷新虚拟行提供钩子。键盘焦点进入视口内被滚出可见区的后代时，滚动视口会尽量把该目标完整滚入视口；焦点落在滚动条本身时不会把它当正文处理。模板自定义时需保留 `PART_Content`，否则内容不会被投递给正确的视口。
