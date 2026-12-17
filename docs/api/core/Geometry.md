# Point、Size、Rect 与边距：从布局到命中

[公开声明](../../../include/jewel/core/geometry.hpp) · [绘制](../drawing.md) · [输入](Input.md)

这些类型按值传递，默认各分量为零。`Point{x, y}` 表示位置，`Size{width, height}` 表示尺寸，`Rect{x, y, width, height}` 将两者合在一起。它们都不记录坐标原点或 DPI；调用者必须保证参与运算的数据在同一坐标系中。

## 为什么相邻按钮不会同时命中公共边

`Rect::contains(point)` 判断 `x ≤ point.x < right()` 和 `y ≤ point.y < bottom()`。左、上边缘属于当前矩形，右、下边缘不属于。相邻区域可直接共用一条边，不应为了排除重复命中而手动减去 1 像素。

```cpp
#include <jewel/core/geometry.hpp>
#include <cassert>

void checkBoxes() {
    using namespace jewel;
    Rect left{10, 20, 80, 40};
    Rect right{left.right(), 20, 80, 40};
    Point edge{90, 30};
    assert(!left.contains(edge) && right.contains(edge));
    assert(!left.intersects(right) && left.intersected(right).isEmpty());
    auto strip = left.united(right);
    auto content = Thickness::symmetric(12, 8).deflate(strip);
    assert((content == Rect{22, 28, 136, 24}));
}
```

| 操作 | 结果与边界 |
| --- | --- |
| `right()`、`bottom()` | 分别返回 `x + width`、`y + height`，不是最后一个可命中的像素 |
| `isEmpty()` | 宽或高不是正数即为空，包括 NaN 尺寸。负坐标本身不代表空 |
| `intersects(other)` | 正尺寸矩形只有内部面积重叠才相交。它只比较边缘；输入可能退化时先检查双方 `isEmpty()` |
| `intersected(other)` | 返回裁剪矩形。不相交时宽高为零，原点仍取两个左上角逐分量的较大值，不一定是 `Rect{}` |
| `united(other)` | 返回覆盖两矩形的最小轴对齐包围盒，也包含两块之间的空隙。累积脏区时用首个有效矩形初始化，避免无意带入原点 |

## 边距与四角的参数顺序不同

`Thickness{left, top, right, bottom}` 按**左、上、右、下**排列；`all(v)` 四边相同，`symmetric(horizontal, vertical)` 先左右、后上下。`shrink(size)` 扣除两侧边宽并将尺寸下限夹到 0；`grow(size)` 加回两侧边宽；`deflate(rect)` 还会把原点移动到内边距之后。空间已经被夹为 0 时，反向扩张不一定恢复原尺寸。

`CornerRadii` 与 `CornerSmoothing` 按**左上、右上、右下、左下**顺时针排列。`CornerRadii::uniform(r)` 统一半径，单位 DIP。平滑度没有长度单位，0 代表圆弧，1 表示连续曲率。字段按精确值比较；经过非整数 DPI 换算后需要容差时，应在调用层明确选定误差范围。
