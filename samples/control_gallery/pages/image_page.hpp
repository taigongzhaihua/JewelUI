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

class ImagePage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Image",
        .group = "媒体",
        .description = "演示位图在固定边界内的自动、平铺、拉伸、等比适应、原尺寸与等比裁剪。",
        .sourcePath = "samples/control_gallery/pages/image_page.hpp",
    };

    explicit ImagePage(Dispatcher& dispatcher) : Page(dispatcher) {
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
        return Bitmap::fromPixels(Size{static_cast<float>(width), static_cast<float>(height)},
                                  pixels);
    }

    Element frame(Element content) {
        Border border;
        border.cornerRadius(12.0f)
            .background(theme().brush(style::ColorRole::SurfaceContainerHighest));
        border.minWidth(168.0f)
            .maxWidth(168.0f)
            .minHeight(96.0f)
            .maxHeight(96.0f);
        border.children({std::move(content)});
        return Element(std::move(border));
    }

    Element framed(ImageBrush source) {
        Image image{std::move(source)};
        image.cornerRadius(8.0f);
        return frame(Element(std::move(image)));
    }

    Element framed(Bitmap bitmap) {
        Image image{std::move(bitmap)};
        image.cornerRadius(8.0f);
        return frame(Element(std::move(image)));
    }

    std::vector<DemoCase> examples() {
        const Bitmap smallBitmap = checkerBitmap(64, 64, 8);
        const Bitmap largeBitmap = checkerBitmap(256, 128, 16);
        return {
            demoCase(
                "自动（默认）",
                "Image small{smallBitmap}; // 64×64，放得下 → 原尺寸\n"
                "Image large{largeBitmap}; // 256×128，超出边界 → 等比适应\n"
                "small.minWidth(168.0f).maxWidth(168.0f)\n"
                "     .minHeight(96.0f).maxHeight(96.0f);\n"
                "large.minWidth(168.0f).maxWidth(168.0f)\n"
                "     .minHeight(96.0f).maxHeight(96.0f);",
                Row().spacing(24.0f).children({
                    framed(smallBitmap),
                    framed(largeBitmap),
                }),
                "默认自动：位图两轴都不超过边界时保持原尺寸，否则等比缩小到完整放入边界，允许留白。"),
            demoCase(
                "平铺",
                "ImageBrush brush{.image = bitmap,\n"
                "                 .stretch = Stretch::None,\n"
                "                 .tile = TileMode::Tile};\n"
                "Image image{brush};\n"
                "image.minWidth(168.0f).maxWidth(168.0f)\n"
                "     .minHeight(96.0f).maxHeight(96.0f);",
                framed(ImageBrush{.image = smallBitmap,
                                  .stretch = Stretch::None,
                                  .tile = TileMode::Tile}),
                "按原尺寸重复铺满边界，超出部分被控件形状裁剪。"),
            demoCase(
                "拉伸",
                "ImageBrush brush{.image = bitmap,\n"
                "                 .stretch = Stretch::Fill};\n"
                "Image image{brush};\n"
                "image.minWidth(168.0f).maxWidth(168.0f)\n"
                "     .minHeight(96.0f).maxHeight(96.0f);",
                framed(ImageBrush{.image = smallBitmap, .stretch = Stretch::Fill}),
                "两轴独立缩放至填满边界，不保持宽高比。"),
            demoCase(
                "等比适应",
                "ImageBrush brush{.image = bitmap,\n"
                "                 .stretch = Stretch::Uniform};\n"
                "Image image{brush};\n"
                "image.minWidth(168.0f).maxWidth(168.0f)\n"
                "     .minHeight(96.0f).maxHeight(96.0f);",
                framed(ImageBrush{.image = smallBitmap, .stretch = Stretch::Uniform}),
                "等比呈现，全部内容位于边界内，按限制轴填满，另一轴可留白。"),
            demoCase(
                "原尺寸",
                "ImageBrush brush{.image = bitmap,\n"
                "                 .stretch = Stretch::None};\n"
                "Image image{brush};\n"
                "image.minWidth(168.0f).maxWidth(168.0f)\n"
                "     .minHeight(96.0f).maxHeight(96.0f);",
                framed(ImageBrush{.image = smallBitmap, .stretch = Stretch::None}),
                "保持位图原始尺寸，居中放置，不缩放。"),
            demoCase(
                "等比裁剪",
                "ImageBrush brush{.image = bitmap,\n"
                "                 .stretch = Stretch::UniformToFill};\n"
                "Image image{brush};\n"
                "image.minWidth(168.0f).maxWidth(168.0f)\n"
                "     .minHeight(96.0f).maxHeight(96.0f);",
                framed(ImageBrush{.image = smallBitmap, .stretch = Stretch::UniformToFill}),
                "等比缩放至填满边界，不允许留白，超出边界的内容被裁剪。"),
        };
    }
};

} // namespace gallery
