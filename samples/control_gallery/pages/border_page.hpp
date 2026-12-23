#pragma once

#include <jewel/ui/controls/border.hpp>
#include <jewel/ui/properties.hpp>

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
        namespace p = jewel::properties;
        const Theme& palette = theme();
        const Brush accent = palette.brush(style::ColorRole::Primary);
        const Brush tint = palette.brush(style::ColorRole::PrimaryContainer);
        return {
            demoCase(
                "圆角背景与边框",
                "namespace p = jewel::properties;\n"
                "Border()\n"
                "    | p::CornerRadii << CornerRadii::uniform(16.0f)\n"
                "    | p::Background << tint\n"
                "    | p::BorderBrush << accent\n"
                "    | p::BorderThickness << 1.0f\n"
                "    | p::Padding << Thickness::all(16.0f)",
                Border()
                    | p::CornerRadii << CornerRadii::uniform(16.0f)
                    | p::Background << tint
                    | p::BorderBrush << accent
                    | p::BorderThickness << 1.0f
                    | p::Padding << Thickness::all(16.0f)
                    | p::Children << Elements{text("圆角背景、1 DIP 边框与内边距", Scale::BodyMedium)},
                "表面容器最常用的圆角边框形态。"),
            demoCase(
                "非等宽边框",
                "namespace p = jewel::properties;\n"
                "Border()\n"
                "    | p::CornerRadii << CornerRadii::uniform(12.0f)\n"
                "    | p::BorderBrush << accent\n"
                "    | p::BorderThickness << Thickness{6.0f, 1.0f, 1.0f, 1.0f}\n"
                "    | p::Padding << Thickness::all(16.0f)",
                Border()
                    | p::CornerRadii << CornerRadii::uniform(12.0f)
                    | p::BorderBrush << accent
                    | p::BorderThickness << Thickness{6.0f, 1.0f, 1.0f, 1.0f}
                    | p::Padding << Thickness::all(16.0f)
                    | p::Children << Elements{text("左边框 6 DIP，其余三边 1 DIP", Scale::BodyMedium)},
                "四边共用画刷，宽度可以分别设置。"),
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
