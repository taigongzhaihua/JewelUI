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
        .description = "同一幅位图用于图片控件与平铺画刷。",
        .code = "Image(bitmap).cornerRadius(12.0f)",
    };

    explicit ImagePage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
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

    Element preview() {
        const Bitmap checker = checkerBitmap();

        ImageBrush tiled{.image = checker};
        tiled.stretch = Stretch::None;
        tiled.tile = TileMode::Tile;
        return Row().spacing(12.0f).children({
            [&checker] {
                Image image{checker};
                image.cornerRadius(12.0f);
                return Element(std::move(image));
            }(),
            Border()
                .cornerRadius(16.0f)
                .background(tiled)
                .elevation(style::ElevationLevel::Level1)
                .padding(Thickness::all(12.0f))
                .children({text("图像画刷直接做背景：平铺 + 圆角", Scale::BodyMedium)}),
        });
    }
};

} // namespace gallery
