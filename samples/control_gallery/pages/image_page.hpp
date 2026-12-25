#pragma once

#include <jewel/graphics/image_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/image.hpp>

#include <cstdint>
#include <utility>
#include <vector>

#include "../control_page.hpp"

namespace gallery {

class ImagePage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Image",
        .group = "媒体",
        .description = "演示位图在固定边界内的自动、平铺、拉伸、等比适应、原尺寸与等比裁剪。",
        .sourcePath = "samples/control_gallery/pages/image_page.hpp",
    };

    explicit ImagePage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    static Bitmap checkerBitmap(int width, int height, int cell) {
        std::vector<std::uint8_t> pixels(
            static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u, 0);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const bool light = ((x / cell) + (y / cell)) % 2 == 0;
                const std::size_t index =
                    (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                     static_cast<std::size_t>(x)) *
                    4u;
                pixels[index + 0] = light ? 0xFF : 0x67;
                pixels[index + 1] = light ? 0xFF : 0x50;
                pixels[index + 2] = light ? 0xFF : 0xA4;
                pixels[index + 3] = 0xFF;
            }
        }
        return Bitmap::fromPixels(jewel::Size{static_cast<float>(width), static_cast<float>(height)},
                                  pixels);
    }

    Element frame(Element content) {
        return Border() | properties::CornerRadii << CornerRadii::uniform(12.0f)
            | Background << theme().brush(style::ColorRole::SurfaceContainerHighest)
            | MinWidth << 168.0f | MaxWidth << 168.0f
            | MinHeight << 96.0f | MaxHeight << 96.0f
            | Children << Elements{std::move(content)};
    }

    Element framed(ImageBrush source) {
        return frame(Image(std::move(source))
                     | properties::CornerRadii << CornerRadii::uniform(8.0f));
    }

    Element framed(Bitmap bitmap) {
        return frame(Image(std::move(bitmap))
                     | properties::CornerRadii << CornerRadii::uniform(8.0f));
    }

    std::vector<DemoCase> examples() {
        const Bitmap smallBitmap = checkerBitmap(64, 64, 8);
        const Bitmap largeBitmap = checkerBitmap(256, 128, 16);
        return {
            demoCase(
                "自动（默认）",
                "auto framed = [](Image image) {\n"
                "    return std::move(image)\n"
                "        | MinWidth << 168.0f | MaxWidth << 168.0f\n"
                "        | MinHeight << 96.0f | MaxHeight << 96.0f;\n"
                "};\n"
                "// smallBitmap 为 64×64：放得下 → 原尺寸\n"
                "// largeBitmap 为 256×128：超出边界 → 等比适应\n"
                "Element small = framed(Image(smallBitmap));\n"
                "Element large = framed(Image(largeBitmap));",
                Row() | Spacing << (24.0f) | Children << Elements{
                    framed(smallBitmap),
                    framed(largeBitmap),
                },
                "默认自动：位图两轴都不超过边界时保持原尺寸，否则等比缩小到完整放入边界，允许留白。"),
            demoCase(
                "平铺",
                "ImageBrush brush{.image = bitmap,\n"
                "                 .stretch = Stretch::None,\n"
                "                 .tile = TileMode::Tile};\n"
                "Element image = Image(brush)\n"
                "    | MinWidth << 168.0f | MaxWidth << 168.0f\n"
                "    | MinHeight << 96.0f | MaxHeight << 96.0f;",
                framed(ImageBrush{.image = smallBitmap,
                                  .stretch = Stretch::None,
                                  .tile = TileMode::Tile}),
                "按原尺寸重复铺满边界，超出部分被控件形状裁剪。"),
            demoCase(
                "拉伸",
                "ImageBrush brush{.image = bitmap,\n"
                "                 .stretch = Stretch::Fill};\n"
                "Element image = Image(brush)\n"
                "    | MinWidth << 168.0f | MaxWidth << 168.0f\n"
                "    | MinHeight << 96.0f | MaxHeight << 96.0f;",
                framed(ImageBrush{.image = smallBitmap, .stretch = Stretch::Fill}),
                "两轴独立缩放至填满边界，不保持宽高比。"),
            demoCase(
                "等比适应",
                "ImageBrush brush{.image = bitmap,\n"
                "                 .stretch = Stretch::Uniform};\n"
                "Element image = Image(brush)\n"
                "    | MinWidth << 168.0f | MaxWidth << 168.0f\n"
                "    | MinHeight << 96.0f | MaxHeight << 96.0f;",
                framed(ImageBrush{.image = smallBitmap, .stretch = Stretch::Uniform}),
                "等比呈现，全部内容位于边界内，按限制轴填满，另一轴可留白。"),
            demoCase(
                "原尺寸",
                "ImageBrush brush{.image = bitmap,\n"
                "                 .stretch = Stretch::None};\n"
                "Element image = Image(brush)\n"
                "    | MinWidth << 168.0f | MaxWidth << 168.0f\n"
                "    | MinHeight << 96.0f | MaxHeight << 96.0f;",
                framed(ImageBrush{.image = smallBitmap, .stretch = Stretch::None}),
                "保持位图原始尺寸，居中放置，不缩放。"),
            demoCase(
                "等比裁剪",
                "ImageBrush brush{.image = bitmap,\n"
                "                 .stretch = Stretch::UniformToFill};\n"
                "Element image = Image(brush)\n"
                "    | MinWidth << 168.0f | MaxWidth << 168.0f\n"
                "    | MinHeight << 96.0f | MaxHeight << 96.0f;",
                framed(ImageBrush{.image = smallBitmap, .stretch = Stretch::UniformToFill}),
                "等比缩放至填满边界，不允许留白，超出边界的内容被裁剪。"),
        };
    }
};

} // namespace gallery
