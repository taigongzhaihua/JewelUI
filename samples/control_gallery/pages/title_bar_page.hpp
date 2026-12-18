#pragma once

#include <jewel/ui/controls/title_bar.hpp>

#include "../control_page.hpp"

namespace gallery {

class TitleBarPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "TitleBar",
        .group = "导航",
        .description = "拖动标题栏移动窗口，双击最大化，右键打开系统菜单。",
        .code = "TitleBar(\"JewelUI\").showMaximize(false)",
    };

    explicit TitleBarPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() { return TitleBar("自定义标题栏").showMaximize(false).minWidth(520.0f); }
};

} // namespace gallery
