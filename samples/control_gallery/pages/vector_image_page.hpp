#pragma once

#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class VectorImagePage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "VectorImage",
        .group = "媒体",
        .description = "演示同一矢量图标的不同尺寸与着色方式。",
        .sourcePath = "samples/control_gallery/pages/vector_image_page.hpp",
    };

    explicit VectorImagePage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    static Element iconAt(float size) {
        return Element(VectorImage(style::standardIcon<style::StandardIcon::Home>())
                           | MinWidth << (size)
                           | MaxWidth << (size)
                           | MinHeight << (size)
                           | MaxHeight << (size));
    }

    std::vector<DemoCase> examples() {
        SvgPalette palette;
        palette.currentColor = Color::fromArgb(0xFF6750A4);
        const SvgDocument home = style::standardIcon<style::StandardIcon::Home>();
        return {
            demoCase(
                "不同尺寸",
                "VectorImage(style::standardIcon<StandardIcon::Home>())\n"
                "    | MinWidth << 24.0f | MaxWidth << 24.0f\n"
                "    | MinHeight << 24.0f | MaxHeight << 24.0f",
                Row() | Spacing << (24.0f) | Children << Elements{
                    iconAt(24.0f),
                    iconAt(48.0f),
                    iconAt(96.0f),
                },
                "SVG 图标按任意尺寸缩放仍保持清晰。"),
            demoCase(
                "调色板与乘色",
                "VectorImage(icon)\n"
                "    | Palette << SvgPalette{.currentColor = Color::fromArgb(0xFF6750A4)}\n"
                "    | Tint << Color::fromArgb(0xFFEADDFF)",
                Row() | Spacing << 24.0f | Children << Elements{
                    VectorImage(home) | Palette << palette
                        | Tint << Color::fromArgb(0xFFEADDFF)
                        | MinWidth << 48.0f | MaxWidth << 48.0f
                        | MinHeight << 48.0f | MaxHeight << 48.0f,
                },
                "currentColor 由调色板解析，tint 统一乘色。"),
        };
    }
};

} // namespace gallery
