#pragma once

#include <jewel/ui/controls/stack.hpp>

#include "../control_page.hpp"

namespace gallery {

class ColumnPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Column",
        .group = "布局",
        .description = "沿垂直方向依次排列子元素。",
        .code = "Column().spacing(12.0f)",
    };

    explicit ColumnPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() { return Column().spacing(12.0f).children({Button("上"), Button("下")}); }
};

} // namespace gallery
