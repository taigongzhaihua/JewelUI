# 图形与文本

[使用手册](README.md) · [图形](../../include/jewel/graphics) · [文本](../../include/jewel/text) · [绘制上下文](../../include/jewel/ui/paint_context.hpp)

## 绘制一张带文字的卡片

在自定义控件的 `paint(PaintContext&)` 中传入 `localBounds()`。这里使用控件局部 DIP 坐标；`dpiScale()` 表示每 DIP 对应的设备像素数，不要再把坐标乘一次缩放。

```cpp
#include <jewel/jewel.hpp>

void paintCard(jewel::PaintContext& ctx, jewel::Rect bounds) {
    using namespace jewel;
    if (bounds.width <= 24.0f || bounds.height <= 24.0f) return;
    auto shape = rectShape(bounds, CornerRadii::uniform(12.0f));
    TextStyle style;
    style.font = Font::systemUI(16.0f);
    auto label = TextLayout::create("构建完成", style, bounds.width - 24.0f,
                                    ctx.dpiScale());
    ctx.drawShape(shape, SolidBrush{Color::fromArgb(0xFF17375E)});
    ctx.pushClip(shape);
    ctx.drawText(label, {bounds.x + 12.0f, bounds.y + 12.0f},
                 SolidBrush{Color::fromArgb(0xFFFFFFFF)});
    ctx.popClip();
}
```

绘制顺序决定覆盖关系。先画背景，再画文字和前景；反过来绘制不透明背景会遮住文字。`pushClip` 与 `popClip`、`pushLayer` 与 `popLayer` 分别配对，避免在中间提前返回。窗口传入的上下文由宿主管理；只有自己创建记录上下文时才调用 `finish()` 取得显示列表。

## 几何、画刷和命中

| 问题 | 入口 | 使用建议 |
| --- | --- | --- |
| 画什么 | [Shape](../../include/jewel/graphics/shape.hpp)、`rectShape`、`EllipseShape`、`PolygonShape`、`PathShape`、`GroupShape` | 圆角矩形直接用 `CornerRadii::uniform`；复杂轮廓用 [Path](../../include/jewel/graphics/path.hpp)，多个几何组合用组形状 |
| 如何填充 | [Brush](../../include/jewel/graphics/brush.hpp)、`SolidBrush`、`LinearGradientBrush`、`RadialGradientBrush`、`ImageBrush` | `Brush::none()` 表示不填充。渐变用 `stops` 指定位置和颜色；图片填充可复用已有形状 |
| 如何描边 | [StrokeStyle](../../include/jewel/graphics/stroke_style.hpp)、`BorderStyle`、`ShadowStyle` | `drawShape(shape, fill, stroke)` 在填充上描边；仅轮廓可传空填充。专用边框与阴影分别用 `drawBorder`、`drawShadow` |
| 如何处理整组内容 | `pushLayer(opacity, blurRadius)` | 整组透明度不同于分别给重叠对象降透明度；模糊半径单位 DIP。材质与背景效果参见[效果示例](../../samples/effects_showcase/main.cpp) |
| 点击是否落在形状内 | [hitTestShape](../../include/jewel/graphics/shape_hit.hpp) | 点和形状必须在同一坐标系，结果区分内部、边界带和外部；容差单位 DIP，负值按 0 处理 |

[Color](../../include/jewel/graphics/color.hpp) 的 `fromArgb(0xAARRGGBB)` 高字节是透明度，`fromHex(0xRRGGBB)` 用于不透明 RGB。把六位 RGB 数传给 `fromArgb` 会得到透明颜色。浮点 sRGB 输入用 `fromSrgb(r,g,b,a)`。

## 位图和 SVG

1. [Bitmap](../../include/jewel/graphics/bitmap.hpp) 的 `loadFromFile(path)` 接受文件路径，`decode(encoded)` 接受编码字节。两者都返回 `Result<Bitmap>`；读取 `error()` 区分加载失败，成功才将 `value()` 交给图片控件。
2. 已有原始像素时使用 `fromPixels`，传像素尺寸和逐行紧密排列的 RGBA8 数据，每像素 4 字节。不要把 PNG 文件字节或平台 BGRA 缓冲直接当作 RGBA。用 `isPremultiplied()` 核对透明度约定。`pixelSize()` 不是布局尺寸。
3. [SvgDocument::parse](../../include/jewel/graphics/svg_document.hpp) 接收 SVG **文本**而非路径，返回 `Result<SvgDocument>`。简单显示使用 [VectorImage](controls/VectorImage.md)；自绘时用 `viewBox()` 查看源坐标，`placement(target)` 计算目标变换，`toShapes(palette)` 解析填充与描边，再用 `SvgShape::transformed(transform)` 应用放置变换——它会同步缩放随形描边的线宽、偏移与虚线长度；`non-scaling-stroke` 保持屏幕宽度。只应用一次放置变换。
4. 不在每帧 `paint()` 中重复读文件或解析文档。保存成功的资源，源数据改变时替换，并请求重绘。

## 字体、测量与编辑命中

[Font](../../include/jewel/text/font.hpp) 描述字体选择。界面文字可从 `Font::systemUI(size)` 开始；应用字体用 `FontManager::instance().loadFromFile(path)` 加载，成功后 `Font::fromFamily(family, size)`。`withSize`、`withWeight`、`withFallback` 返回新值，需要接住返回值。缺字可先用 `missingGlyphs(font, utf8)` 检查，不必直接修改全局回退链。

[TextStyle](../../include/jewel/text/text_style.hpp) 组合字体、前景、行高等属性。[TextLayout](../../include/jewel/text/text_layout.hpp) 是可跨线程共享的不可变布局。`create(utf8, style, maxWidth, dpiScale)` 的宽度不大于 0 时不限制宽度；如果希望换行，既要设定换行策略，也要传入有效宽度。文本、样式、可用宽度或 DPI 变化后重新获取布局。

| 需求 | 调用 | 坐标与偏移 |
| --- | --- | --- |
| 计算控件期望尺寸 | `metrics()`、`width()`、`height()`、`lineCount()` | 尺寸按 DIP 返回；另加控件自己的内边距 |
| 将点击映射到文字 | `hitTest(localPoint)` | 先减去 `drawText` 的原点，检查 `inside` 和 `trailing` |
| 显示插入符 | `caretRect(byteOffset, trailing)` | 传 UTF-8 字形簇起始字节偏移，`trailing` 选择后沿 |
| 绘制选择 | `selectionRect(startByte, endByte)` | 返回多个矩形，逐个加回文字原点；跨行时不能只取首个矩形 |

例如 `"A中B"` 的 `B` 起始字节偏移是 **4**，不是 2。组合字符还可能共享一个字形簇。编辑定位应使用布局的命中结果，而不是按平均字宽或字符数估算。
