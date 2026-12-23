#pragma once

#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class VectorImagePage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "VectorImage",
        .group = "媒体",
        .description = "演示同一矢量图标的不同尺寸与着色方式。",
        .sourcePath = "samples/control_gallery/pages/vector_image_page.hpp",
    };

    explicit VectorImagePage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    static Element iconAt(float size) {
        return Element(VectorImage(style::standardIcon<style::StandardIcon::Home>())
                           .minWidth(size)
                           .maxWidth(size)
                           .minHeight(size)
                           .maxHeight(size));
    }

    std::vector<DemoCase> examples() {
        SvgPalette palette;
        palette.currentColor = Color::fromArgb(0xFF6750A4);
        VectorImage tinted(style::standardIcon<style::StandardIcon::Home>());
        tinted.palette(palette).tint(Color::fromArgb(0xFFEADDFF));
        return {
            demoCase(
                "不同尺寸",
                "VectorImage(style::standardIcon<StandardIcon::Home>())\n"
                "    .minWidth(24.0f).maxWidth(24.0f)\n"
                "    .minHeight(24.0f).maxHeight(24.0f)",
                Row().spacing(24.0f).children({
                    iconAt(24.0f),
                    iconAt(48.0f),
                    iconAt(96.0f),
                }),
                "SVG 图标按任意尺寸缩放仍保持清晰。"),
            demoCase(
                "调色板与乘色",
                "VectorImage(icon)\n"
                "    .palette(SvgPalette{.currentColor = Color::fromArgb(0xFF6750A4)})\n"
                "    .tint(Color::fromArgb(0xFFEADDFF))",
                Row().spacing(24.0f).children({
                    std::move(tinted)
                        | properties::MinWidth << 48.0f
                        | properties::MaxWidth << 48.0f
                        | properties::MinHeight << 48.0f
                        | properties::MaxHeight << 48.0f,
                }),
                "currentColor 由调色板解析，tint 统一乘色。"),
        };
    }
};

} // namespace gallery
