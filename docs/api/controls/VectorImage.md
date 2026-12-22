# VectorImage：显示已解析的 SVG 文档

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/vector_image.hpp) · [SVG 解析与绘制](../drawing.md) · [SvgDocument](../../../include/jewel/graphics/svg_document.hpp)

`jewel::VectorImage` 绘制不可变的 `SvgDocument`，不负责读取文件或解析路径。先用 `SvgDocument::parse(UTF-8 文本)` 解析，并检查 `Result`；文档解析失败时由调用方选择占位、重试或错误信息。

```cpp
#include <jewel/graphics/svg_document.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <cassert>

void configureVectorImage() {
    auto parsed = jewel::SvgDocument::parse(
        R"(<svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="8" fill="currentColor"/></svg>)");
    assert(parsed);

    jewel::VectorImage icon(std::move(parsed).value());
    icon.palette({.currentColor = jewel::Color::fromArgb(0xFF6750A4)})
        .stretch(jewel::Stretch::Uniform);
}
```

## 文档、颜色和拉伸

`document()` 返回共享的不可变 SVG 文档句柄；多个 VectorImage 可共用解析结果。`naturalSize()` 返回文档声明尺寸或 viewBox 尺寸，空文档返回零尺寸。新文档自然尺寸变化时重新测量，否则只重绘。

`palette()` 为 SVG 中延迟解析的 `currentColor` 提供颜色，默认黑色；换调色板不会重新解析 SVG 文本。`tint()` 将颜色通道乘到纯色和渐变填充/描边上，默认白色（不改变颜色）。`stretch()` 默认 `Uniform`，支持 `Auto`、`None`、`Fill`、`Uniform` 和 `UniformToFill`。`UniformToFill` 或 `None` 的绘制可能超出内容槽，控件会裁剪到槽位。放大或缩小时，矢量几何与 `ScaleWithShape` 描边（线宽、偏移、虚线长度）会一起按放置变换缩放，保证不同尺寸下图形的线宽比例一致；显式声明 `vector-effect="non-scaling-stroke"` 的描边保持屏幕 DIP 宽度。同一路径内互相重叠的描边子路径会先合并为并集，去掉内部轮廓边，避免放大后交叉处出现细微接缝；相邻且画刷与描边样式相同的纯描边元素也会合并为同一条描边路径（例如 Home 图标的门框与屋身），重叠处只做一次抗锯齿覆盖，不会在底边叠出凸起。

解析器只支持 `SvgDocument` 文档契约列出的 SVG 元素和属性；不支持的内容会被忽略并记录在 `warnings()`，不能假定浏览器完整 SVG 功能均可用。文档可跨线程共享；控件属性和 UI 树更新仍在 UI 线程执行。避免在每帧绘制中重复解析文本。形状边缘按像素方框内的精确面积覆盖率抗锯齿，并在亮色表面上对深色描边做 sRGB 感知补偿，斜线不会随次像素相位出现线宽波动。

## 内置标准图标

`jewel::style::standardIcon<Icon>()` 直接给出框架随附的 Lucide 标准图标，枚举与 191 枚图标定义在 [standard_icons.hpp](../../../include/jewel/style/standard_icons.hpp)。模板实参是编译期常量：每枚图标在独立翻译单元中实现，只有实际引用的图标会进入最终可执行文件。

```cpp
#include <jewel/style/standard_icons.hpp>
#include <jewel/ui/controls/vector_image.hpp>

jewel::VectorImage saveIcon(
    jewel::style::standardIcon<jewel::style::StandardIcon::Save>());
```

图标统一为 24×24 用户坐标、2 DIP 圆头描边，`currentColor` 可由 `VectorImage::palette()` 或所在控件的文字色解析。多路径图标中样式一致的描边会合并后统一展开描边轮廓，避免重叠处出现抗锯齿接缝。未定义的枚举值返回空文档；图标清单与生成脚本见仓库 `tools/standard_icons.json`、`third_party/lucide`。
