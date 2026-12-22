#pragma once

#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/controls/image.hpp>

#include "../control_page.hpp"

namespace gallery {

class ImagePage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Image",
        .group = "媒体",
        .description = "演示圆角位图与平铺图像画刷。",
        .sourcePath = "samples/control_gallery/pages/image_page.hpp",
    };

    explicit ImagePage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    static Bitmap checkerBitmap() {
        constexpr int kSide = 64;
        constexpr int kCell = 8;
        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(kSide) * kSide * 4u, 0);
        for (int y = 0; y < kSide; ++y) {
            for (int x = 0; x < kSide; ++x) {
                const bool light = ((x / kCell) + (y / kCell)) % 2 == 0;
                const std::size_t index = (static_cast<std::size_t>(y) * kSide + x) * 4u;
                pixels[index + 0] = light ? 0xFF : 0x67;
                pixels[index + 1] = light ? 0xFF : 0x50;
                pixels[index + 2] = light ? 0xFF : 0xA4;
                pixels[index + 3] = 0xFF;
            }
        }
        return Bitmap::fromPixels(Size{static_cast<float>(kSide), static_cast<float>(kSide)},
                                  pixels);
    }

    std::vector<DemoCase> examples() {
        const Bitmap checker = checkerBitmap();
        ImageBrush tiled{.image = checker};
        tiled.stretch = Stretch::None;
        tiled.tile = TileMode::Tile;

        Image image{checker};
        image.cornerRadius(12.0f);
        return {
            demoCase(
                "圆角位图",
                "Image image{bitmap};\n"
                "image.cornerRadius(12.0f);\n"
                "Element(std::move(image))",
                Element(std::move(image)),
                "位图控件按自然尺寸测量并绘制，可设置圆角。"),
            demoCase(
                "平铺图像画刷",
                "ImageBrush tiled{.image = bitmap};\n"
                "tiled.stretch = Stretch::None;\n"
                "tiled.tile = TileMode::Tile;\n"
                "Border().background(tiled).cornerRadius(16.0f)",
                Border()
                    .cornerRadius(16.0f)
                    .background(tiled)
                    .elevation(style::ElevationLevel::Level1)
                    .padding(Thickness::all(12.0f))
                    .children({text("图像画刷直接做背景：平铺 + 圆角", Scale::BodyMedium)}),
                "图像画刷可作为任意形状的背景，并支持平铺与裁剪。"),
        };
    }
};

} // namespace gallery
