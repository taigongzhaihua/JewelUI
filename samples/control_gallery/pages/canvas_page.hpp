#pragma once

#include <jewel/ui/controls/canvas.hpp>

#include "../control_page.hpp"

namespace gallery {

class CanvasPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Canvas",
        .group = "布局",
        .description = "演示按坐标绝对定位与层叠。",
        .sourcePath = "samples/control_gallery/pages/canvas_page.hpp",
    };

    explicit CanvasPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "绝对定位",
                "Canvas() | Children << Elements{\n"
                "    Canvas::place(Button(\"原点\"), 0, 0),\n"
                "    Canvas::place(Button(\"偏移\"), 64, 32),\n"
                "}",
                Canvas()
                    | Children << Elements{Canvas::place(Button("原点"), 0, 0),
                               Canvas::place(Button("偏移"), 64, 32)}
                    | MinWidth << (220.0f)
                    | MinHeight << (96.0f),
                "子元素按相对左上角的坐标定位，不参与流式布局。"),
            demoCase(
                "重叠放置",
                "Canvas() | Children << Elements{\n"
                "    Canvas::place(Button(\"底层\"), 0, 0),\n"
                "    Canvas::place(Button(\"上层\"), 40, 24),\n"
                "}",
                Canvas()
                    | Children << Elements{Canvas::place(Button("底层"), 0, 0),
                               Canvas::place(Button("上层"), 40, 24)}
                    | MinWidth << (220.0f)
                    | MinHeight << (96.0f),
                "后声明的子元素覆盖在先声明的上方。"),
        };
    }
};

} // namespace gallery
