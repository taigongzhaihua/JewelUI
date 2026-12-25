# Image：位图控件与 ImageBrush

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/image.hpp) · [图形与资源加载](../drawing.md) · [ImageBrush](../../../include/jewel/graphics/image_brush.hpp)

`jewel::Image` 绘制已经解码的位图；它不读取文件，也不返回加载错误。先通过 `Bitmap::loadFromFile()` 或 `Bitmap::decode()` 获取 `Result<Bitmap>`，成功后再把位图交给控件。异步加载和错误占位属于应用层责任。

```cpp
#include <jewel/graphics/bitmap.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/ui/controls/image.hpp>
#include <utility>

jewel::Ref<jewel::Image> makeThumbnail(jewel::Bitmap bitmap) {
    return jewel::Ref<jewel::Image>(new jewel::Image(std::move(bitmap)));
}
```

`makeThumbnail` 接收已解码位图。实际读取文件时先检查 `Bitmap::loadFromFile(path)` 返回的 `Result`，把失败交给应用的错误处理，再将成功的位图传入该函数。

## 选择源和绘制模式

直接传 `Bitmap` 构造时默认使用 `Stretch::Auto`：位图两轴都不超过控件边界时保持原尺寸并居中，否则等比缩小到完整放入边界（允许留白，不放大）。

需要明确指定模式时传 `ImageBrush`，或通过 `source(ImageBrush)` 更新。画刷可统一保存位图、源矩形、拉伸、平铺、九宫格、采样插值、纹理变换和色调；修改这些字段后重新赋值给 `source()`。`ImageBrush` 自身的默认 `stretch` 仍是 `Stretch::Fill`（便于画刷背景和九宫格），`Image(ImageBrush)` 会遵循画刷里的设置。

| 模式 | 配置 | 绘制语义 |
| --- | --- | --- |
| 自动（默认） | `Image(Bitmap)` / `Stretch::Auto` | 两轴都不超过边界时保持原尺寸，否则按等比适应缩小 |
| 平铺 | `Stretch::None` + `TileMode::Tile` | 按原始尺寸重复铺满边界，超出部分的重复块被裁剪 |
| 拉伸 | `Stretch::Fill` | 两轴独立拉伸至填满边界，可能改变宽高比 |
| 等比适应 | `Stretch::Uniform` | 等比呈现，全部内容位于边界内，按较小的缩放比完整放入，可留白 |
| 原尺寸 | `Stretch::None` | 保持位图原始尺寸并居中 |
| 等比裁剪 | `Stretch::UniformToFill` | 等比呈现并填满边界，不允许留白，超出部分裁剪 |

`TileMode` 控制重复平铺，`Interpolation` 控制缩放采样；九宫格适合边角不应随中心拉伸的素材。细节见 [ImageBrush 声明](../../../include/jewel/graphics/image_brush.hpp)。

设置 `cornerRadius` 后，图像按控件外框的形状裁剪；居中留白、平铺、拉伸等模式共用这一条裁剪边界，不会按图像内容矩形另裁一层圆角。

## 尺寸与更新

`naturalSize()` 返回位图的自然像素尺寸，空位图为零尺寸。`Image` 的测量保留资源尺寸，只按有限的内容宽度收缩宽度；默认 `Stretch::Auto` 会按最终内容盒判断是否需要等比缩小。要让图片适配固定区域，可用父布局或最小/最大尺寸约束控件边界。

更换位图会触发重新测量；位图相同、仅画刷参数改变时只需重绘。空源不绘制且测得空尺寸。图像句柄由画刷持有，复制资源会共享底层位图；控件及其属性更新只在 UI 线程执行。
