# Image：位图控件与 ImageBrush

[控件概览](../controls.md) · [公开声明](../../../include/jewel/ui/controls/image.hpp) · [图形与资源加载](../drawing.md) · [ImageBrush](../../../include/jewel/graphics/image_brush.hpp)

`jewel::Image` 绘制已经解码的位图；它不读取文件，也不返回加载错误。先通过 `Bitmap::loadFromFile()` 或 `Bitmap::decode()` 获取 `Result<Bitmap>`，成功后再把位图交给控件。异步加载和错误占位属于应用层责任。

```cpp
#include <jewel/graphics/bitmap.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/ui/controls/image.hpp>
#include <utility>

jewel::Ref<jewel::Image> makeThumbnail(jewel::Bitmap bitmap) {
    jewel::ImageBrush brush;
    brush.image = std::move(bitmap);
    brush.stretch = jewel::Stretch::Uniform;
    return jewel::Ref<jewel::Image>(new jewel::Image(std::move(brush)));
}
```

`makeThumbnail` 接收已解码位图。实际读取文件时先检查 `Bitmap::loadFromFile(path)` 返回的 `Result`，把失败交给应用的错误处理，再将成功的位图传入该函数。

## 选择源和拉伸方式

直接传 `Bitmap` 构造时使用 `Stretch::Fill`，会填满内容盒且可能改变宽高比。需要控制绘制方式时传 `ImageBrush`，或通过 `source(ImageBrush)` 更新。画刷可统一保存位图、源矩形、拉伸、平铺、九宫格、采样插值、纹理变换和色调；修改这些字段后重新赋值给 `source()`。

| `Stretch` | 绘制语义 |
| --- | --- |
| `None` | 保持源尺寸 |
| `Fill` | 两轴独立拉伸至目标区域，可能变形 |
| `Uniform` | 等比缩放，完整放进区域，可能留边 |
| `UniformToFill` | 等比缩放填满区域，可能裁切 |

`TileMode` 控制重复平铺，`Interpolation` 控制缩放采样；九宫格适合边角不应随中心拉伸的素材。细节见 [ImageBrush 声明](../../../include/jewel/graphics/image_brush.hpp)。

## 尺寸与更新

`naturalSize()` 返回位图的自然像素尺寸，空位图为零尺寸。`Image` 的测量保留资源尺寸，只按有限的内容宽度收缩宽度；它不会按当前可用高度自动等比缩小。要让图片完整适配固定区域，可由父布局约束尺寸并在 `ImageBrush` 中选用合适的 Stretch。

更换位图会触发重新测量；位图相同、仅画刷参数改变时只需重绘。空源不绘制且测得空尺寸。图像句柄由画刷持有，复制资源会共享底层位图；控件及其属性更新只在 UI 线程执行。
