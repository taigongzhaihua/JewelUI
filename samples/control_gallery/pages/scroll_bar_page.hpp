#pragma once

#include <jewel/ui/controls/scroll_bar.hpp>

#include "../control_page.hpp"

namespace gallery {

class ScrollBarPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ScrollBar",
        .group = "滚动",
        .description = "拖动滑块或点击轨道翻页。",
        .code = "ScrollBar().orientation(Orientation::Horizontal)",
    };

    explicit ScrollBarPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return ScrollBar()
            .orientation(Orientation::Horizontal)
            .maximum(100.0f)
            .viewportSize(25.0f)
            .value(35.0f)
            .minWidth(400.0f)
            .minHeight(20.0f);
    }
};

} // namespace gallery
