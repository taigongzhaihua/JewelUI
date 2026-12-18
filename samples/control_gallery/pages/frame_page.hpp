#pragma once

#include <jewel/ui/controls/frame.hpp>

#include "../control_page.hpp"
#include "tab_control_page.hpp"

namespace gallery {

class FramePage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Frame",
        .group = "导航",
        .description = "打开另一页，再用上方的后退与前进恢复页面。",
        .code = "frame()->navigateTo<TabControlPage>();",
    };

    explicit FramePage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return action("打开 TabControl", [this] { frame()->navigateTo<TabControlPage>(); });
    }
};

} // namespace gallery
