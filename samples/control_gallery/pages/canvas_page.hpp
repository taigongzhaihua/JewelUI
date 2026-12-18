#pragma once

#include <jewel/ui/controls/canvas.hpp>

#include "../control_page.hpp"

namespace gallery {

class CanvasPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Canvas",
        .group = "布局",
        .description = "按相对于左上角的坐标定位子元素。",
        .code = "Canvas::place(Element(Button(\"定位\")), 64, 32)",
    };

    explicit CanvasPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return Canvas()
            .children({Canvas::place(Button("原点"), 0, 0), Canvas::place(Button("偏移"), 64, 32)})
            .minWidth(220.0f)
            .minHeight(96.0f);
    }
};

} // namespace gallery
