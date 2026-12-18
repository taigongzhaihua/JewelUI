#pragma once

#include <jewel/ui/controls/page.hpp>

#include "../control_page.hpp"

namespace gallery {

class PageDemo final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Page",
        .group = "导航",
        .description = "页面承载独立内容，可设置标题和内边距。",
        .code = "Page().title(\"详情\")",
    };

    explicit PageDemo(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() { return demoPage("详情", "这是一个带有 16 DIP 内边距的独立 Page。"); }
};

} // namespace gallery
