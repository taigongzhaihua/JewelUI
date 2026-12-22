#pragma once

#include <jewel/ui/controls/border.hpp>

#include "../control_page.hpp"

namespace gallery {

class BorderPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Border",
        .group = "布局",
        .description = "演示圆角边框、非等宽边框与连续圆角。",
        .sourcePath = "samples/control_gallery/pages/border_page.hpp",
    };

    explicit BorderPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        const Theme& palette = theme();
        const Brush accent = palette.brush(style::ColorRole::Primary);
        const Brush tint = palette.brush(style::ColorRole::PrimaryContainer);
        return {
            demoCase(
                "圆角背景与边框",
                "Border()\n"
                "    .cornerRadius(16.0f)\n"
                "    .background(tint)\n"
                "    .borderBrush(accent)\n"
                "    .borderThickness(Thickness::all(1.0f))\n"
                "    .padding(Thickness::all(16.0f))",
                Border()
                    .cornerRadius(16.0f)
                    .background(tint)
                    .borderBrush(accent)
                    .borderThickness(Thickness::all(1.0f))
                    .padding(Thickness::all(16.0f))
                    .children({text("圆角背景、1 DIP 边框与内边距", Scale::BodyMedium)}),
                "表面容器最常用的圆角边框形态。"),
            demoCase(
                "非等宽边框",
                "Border()\n"
                "    .borderBrush(accent)\n"
                "    .borderThickness(Thickness{6.0f, 1.0f, 1.0f, 1.0f})\n"
                "    .padding(Thickness::all(16.0f))",
                Border()
                    .cornerRadius(12.0f)
                    .borderBrush(accent)
                    .borderThickness(Thickness{6.0f, 1.0f, 1.0f, 1.0f})
                    .padding(Thickness::all(16.0f))
                    .children({text("左边框 6 DIP，其余三边 1 DIP", Scale::BodyMedium)}),
                "四边可以分别设置边框宽度与颜色。"),
            demoCase(
                "连续圆角与抬升",
                "Border()\n"
                "    .cornerRadius(CornerRadii{4.0f, 12.0f, 24.0f, 12.0f}, 0.6f)\n"
                "    .background(tint)\n"
                "    .elevation(style::ElevationLevel::Level3)",
                Border()
                    .cornerRadius(CornerRadii{4.0f, 12.0f, 24.0f, 12.0f}, 0.6f)
                    .background(tint)
                    .elevation(style::ElevationLevel::Level3)
                    .padding(Thickness::all(16.0f))
                    .children({text("四角半径 4 / 12 / 24 / 12，连续平滑 0.6", Scale::BodyMedium)}),
                "四角独立半径与连续曲线可同时使用。"),
        };
    }
};

} // namespace gallery
