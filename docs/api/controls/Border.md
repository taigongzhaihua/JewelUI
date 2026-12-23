# Border：单内容表面、形状和描边

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/border.hpp) · [ContentControl](../ui/ContentControl.md) · [图形与画刷](../drawing.md)

`jewel::Border` 是一个内容宿主，可为单个子元素绘制背景、轮廓、圆角和阴影。它继承 `ContentControl` 的内容与内边距，也继承 `Control` 的背景、描边和阴影属性；与 [Card](Card.md) 相比，Border 提供更细粒度、可自定义的形状和边框。

```cpp
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/properties.hpp>

jewel::Element framedLabel() {
    using namespace jewel;
    using namespace jewel::properties;
    return Border()
        | Background << Brush{SolidBrush{Color::fromArgb(0xFFE8DEF8)}}
        | BorderBrush << Brush{SolidBrush{Color::fromArgb(0xFF6750A4)}}
        | BorderThickness << 1.0f
        | properties::CornerRadii << jewel::CornerRadii::uniform(8.0f)
        | Padding << Thickness::all(12.0f)
        | Children << Elements{TextBlock("已连接")};
}
```

## 外观设置

`BorderBrush` 覆盖四边共用画刷，`BorderThickness` 接受统一宽度 `2.0f` 或左、上、右、下四边的 `Thickness`。未覆盖的项保留各边主题值。主题没有边框时，只指定画刷会绘制 1 DIP；显式零宽度隐藏边框。空画刷和 `std::nullopt` 分别撤销画刷、宽度覆盖。绑定宽度时使用 `Binding<std::optional<Thickness>>`。

旧的 `border(StrokeStyle)` 已移除。将画刷和宽度分别写入上述属性；虚线、端点、连接、斜接限制和缩放模式分别用 `BorderDash`、`BorderLineCap`、`BorderLineJoin`、`BorderMiterLimit` 和 `BorderScaling`。这些高级属性按需存储，移除声明或调用 `clearAttached` 可恢复主题值。

`cornerRadius(float)` 为四角设置相同半径；传 `CornerRadii` 可逐角设置，另一个重载可同时指定平滑度。也可用 `cornerSmoothing()` 单独控制连续圆角程度。`shape(Shape)` 替换默认圆角矩形，传空形状可恢复由控件边界和圆角属性生成的矩形。

显式几何同时作为表面命中形状。自定义几何使用四边最大宽度统一描边，没有画刷时不再产生默认黑线。`BorderOffset` 只用于支持中线偏移的自定义几何，不影响盒形边框。子元素是否裁剪仍由控件树的裁剪属性决定。

颜色、描边与圆角沿用 `Control` 对应属性键，几何使用 `Border::ShapeProperty`。形状变化只影响绘制和命中，不会自动重新测量子内容。Border 不会自动增加内边距；需要内容与边缘留白时显式设置 `padding()`。
