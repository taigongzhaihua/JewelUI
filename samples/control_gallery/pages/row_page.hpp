#pragma once

#include <jewel/ui/controls/stack.hpp>

#include "../control_page.hpp"

namespace gallery {

class RowPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Row",
        .group = "布局",
        .description = "沿水平方向依次排列子元素。",
        .code = "Row().spacing(12.0f)",
    };

    explicit RowPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() { return Row().spacing(12.0f).children({Button("左"), Button("右")}); }
};

} // namespace gallery
