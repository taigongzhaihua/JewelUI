#pragma once

#include <jewel/ui/controls/border.hpp>

#include "../control_page.hpp"

namespace gallery {

class BorderPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Border",
        .group = "布局",
        .description = "比较独立圆角、连续曲线与非等宽边框。",
        .code = "Border().cornerRadius(16.0f)",
    };

    explicit BorderPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        const Theme& palette = theme();
        const Brush accent = palette.brush(style::ColorRole::Primary);
        const Brush tint = palette.brush(style::ColorRole::PrimaryContainer);
        return Border()
            .cornerRadius(CornerRadii{4.0f, 12.0f, 24.0f, 12.0f}, 0.6f)
            .background(tint)
            .elevation(style::ElevationLevel::Level3)
            .borderBrush(accent)
            .borderThickness(Thickness{6.0f, 1.0f, 1.0f, 1.0f})
            .padding(Thickness::all(16.0f))
            .children({text("四角不同圆角 4 / 12 / 24 / 12，左边框 6 DIP，连续圆角 0.6",
                            Scale::BodyMedium)});
    }
};

} // namespace gallery
