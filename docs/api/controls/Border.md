# Border：单内容表面、形状和描边

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/border.hpp) · [ContentControl](../ui/ContentControl.md) · [图形与画刷](../drawing.md)

`jewel::Border` 是一个内容宿主，可为单个子元素绘制背景、轮廓、圆角和阴影。它继承 `ContentControl` 的内容与内边距，也继承 `Control` 的背景、描边和阴影属性；与 [Card](Card.md) 相比，Border 提供更细粒度、可自定义的形状和边框。

```cpp
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/text_block.hpp>

jewel::Element framedLabel() {
    using namespace jewel;
    return Border(Element(TextBlock("已连接")))
        .background(SolidBrush{Color::fromArgb(0xFFE8DEF8)})
        .borderWidth(1.0f)
        .borderBrush(SolidBrush{Color::fromArgb(0xFF6750A4)})
        .cornerRadius(8.0f)
        .padding(Thickness::all(12.0f));
}
```

## 外观设置

`background(Brush)` 设置填充，空画刷表示透明；`border(StrokeStyle)` 设置描边样式。`borderBrush()` 和 `borderThickness()` 可单独覆盖颜色与逐边宽度；未提供逐边宽度时使用 `border()` 的统一宽度。描边居中落在轮廓边界上，部分宽度位于控件边界内。

`cornerRadius(float)` 为四角设置相同半径；传 `CornerRadii` 可逐角设置，另一个重载可同时指定平滑度。也可用 `cornerSmoothing()` 单独控制连续圆角程度。`shape(Shape)` 替换默认圆角矩形，传空形状可恢复由控件边界和圆角属性生成的矩形。

显式几何同时作为表面命中形状。自定义几何下，四边独立宽度不适用，描边回退为统一宽度的 `StrokeStyle`；子元素是否裁剪仍由控件树的裁剪属性决定，不能仅凭背景形状假定内容已被裁切。

颜色、描边与圆角沿用 `Control` 对应属性键，几何使用 `Border::ShapeProperty`。形状变化只影响绘制和命中，不会自动重新测量子内容。Border 不会自动增加内边距；需要内容与边缘留白时显式设置 `padding()`。
