#pragma once

#include <jewel/ui/controls/scroll_bar.hpp>

#include "../control_page.hpp"

namespace gallery {

class ScrollBarPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "ScrollBar",
        .group = "滚动",
        .description = "拖动滑块或点击轨道翻页。",
        .code = "ScrollBar() | properties::Orientation << Orientation::Horizontal",
    };

    explicit ScrollBarPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return ScrollBar()
            | properties::Orientation << (Orientation::Horizontal)
            | Maximum << (100.0f)
            | ViewportSize << (25.0f)
            | Value << (35.0f)
            | MinWidth << (400.0f)
            | MinHeight << (20.0f);
    }
};

} // namespace gallery
