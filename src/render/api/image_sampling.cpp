#include "render/api/image_sampling.hpp"

#include <algorithm>

namespace jewel::render {

namespace {

// 图像与目标在某一轴上的尺寸比；退化时返回 1，让映射退化成恒等。
float ratio(float image, float destination) {
    return destination > 0.0f ? image / destination : 1.0f;
}

} // namespace

std::optional<ImageSampling> describeImageSampling(const ImageBrush& brush, Rect destination) {
    if (brush.image.isEmpty() || !(destination.width > 0.0f) || !(destination.height > 0.0f)) {
        return std::nullopt;
    }
    const Size pixels = brush.image.pixelSize();
    const float imageWidth = pixels.width;
    const float imageHeight = pixels.height;
    if (!(imageWidth > 0.0f) || !(imageHeight > 0.0f)) {
        return std::nullopt;
    }

    // 源矩形先裁剪到图像内再交给着色器；退化时这一笔没有可采样的像素。
    const float u0 = std::clamp(brush.sourceRect.x, 0.0f, 1.0f);
    const float v0 = std::clamp(brush.sourceRect.y, 0.0f, 1.0f);
    const float u1 = std::clamp(brush.sourceRect.x + brush.sourceRect.width, u0, 1.0f);
    const float v1 = std::clamp(brush.sourceRect.y + brush.sourceRect.height, v0, 1.0f);
    if (!(u1 > u0) || !(v1 > v0)) {
        return std::nullopt;
    }

    ImageSampling sampling;
    sampling.rect[0] = u0;
    sampling.rect[1] = v0;
    sampling.rect[2] = u1;
    sampling.rect[3] = v1;

    // 画刷变换作用在目标的归一化空间：镜像、旋转或平移采样位置。位图像素尺寸一并
    // 交给着色器，最近邻采样要靠它把 UV 对齐到纹素中心。
    const Transform2D& transform = brush.transform;
    sampling.transform[0] = transform.m11;
    sampling.transform[1] = transform.m12;
    sampling.transform[2] = transform.m21;
    sampling.transform[3] = transform.m22;
    sampling.offset[0] = transform.dx;
    sampling.offset[1] = transform.dy;
    sampling.offset[2] = imageWidth;
    sampling.offset[3] = imageHeight;

    // 拉伸适配：图像占据目标的比例 f，着色器按 s = 0.5 + (t - 0.5) / f 换算。
    float fillX = 1.0f;
    float fillY = 1.0f;
    switch (brush.stretch) {
    case Stretch::Fill:
        break;
    case Stretch::None:
        fillX = ratio(imageWidth, destination.width);
        fillY = ratio(imageHeight, destination.height);
        break;
    case Stretch::Uniform:
    case Stretch::UniformToFill:
    case Stretch::Auto: {
        if (brush.stretch == Stretch::Auto &&
            imageWidth <= destination.width &&
            imageHeight <= destination.height) {
            // 两轴都放得下时保留自然尺寸，不放大。
            fillX = ratio(imageWidth, destination.width);
            fillY = ratio(imageHeight, destination.height);
            break;
        }
        const float fitX = ratio(destination.width, imageWidth);
        const float fitY = ratio(destination.height, imageHeight);
        const float fit = brush.stretch == Stretch::UniformToFill
                              ? (std::max)(fitX, fitY)
                              : (std::min)(fitX, fitY);
        fillX = ratio(imageWidth * fit, destination.width);
        fillY = ratio(imageHeight * fit, destination.height);
        break;
    }
    }
    if (!(fillX > 0.0f) || !(fillY > 0.0f)) {
        return std::nullopt;
    }
    sampling.scale[0] = 1.0f / fillX;
    sampling.scale[1] = 1.0f / fillY;
    sampling.scale[2] = static_cast<float>(brush.tile);

    std::uint32_t flags = 0;
    if (brush.tile == TileMode::None && (fillX < 1.0f || fillY < 1.0f)) {
        // 图像只占据目标的一部分，剩余片元必须透明；平铺时这一段由重复填充。
        flags |= kImageFlagClipToSource;
    }
    if (brush.interpolation == Interpolation::Nearest) {
        flags |= kImageFlagNearest;
    }
    sampling.scale[3] = static_cast<float>(flags);

    // 九宫格：四角保持源尺寸，中间拉伸。它只在 `Stretch::Fill` 下生效——其他拉伸
    // 方式已经改变了图像的物理尺寸，再分段会让四角与源像素不再一一对应。
    const NineSlice& slice = brush.nineSlice;
    const bool sliced = slice.insets.left > 0.0f || slice.insets.top > 0.0f ||
                        slice.insets.right > 0.0f || slice.insets.bottom > 0.0f;
    if (sliced && brush.stretch == Stretch::Fill) {
        const float leftImage = slice.insets.left / imageWidth;
        const float rightImage = slice.insets.right / imageWidth;
        const float topImage = slice.insets.top / imageHeight;
        const float bottomImage = slice.insets.bottom / imageHeight;
        const float spanX = u1 - u0;
        const float spanY = v1 - v0;

        sampling.breaks[0] = std::clamp(slice.insets.left / destination.width, 0.0f, 0.5f);
        sampling.breaks[1] = 1.0f - std::clamp(slice.insets.right / destination.width, 0.0f, 0.5f);
        sampling.breaks[2] = std::clamp(slice.insets.top / destination.height, 0.0f, 0.5f);
        sampling.breaks[3] =
            1.0f - std::clamp(slice.insets.bottom / destination.height, 0.0f, 0.5f);

        // 源断点表达的是“四角结束的位置”，因此左侧取内缩量、右侧取 1 减内缩量，
        // 再换算到源矩形自己的 0–1 空间。
        sampling.source[0] = std::clamp((leftImage - u0) / spanX, 0.0f, 0.5f);
        sampling.source[1] = std::clamp((1.0f - rightImage - u0) / spanX, 0.5f, 1.0f);
        sampling.source[2] = std::clamp((topImage - v0) / spanY, 0.0f, 0.5f);
        sampling.source[3] = std::clamp((1.0f - bottomImage - v0) / spanY, 0.5f, 1.0f);
    }
    return sampling;
}

} // namespace jewel::render
