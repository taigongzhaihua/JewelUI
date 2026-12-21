#pragma once

#include <jewel/ui/controls/navigation_item.hpp>
#include <jewel/ui/controls/navigation_view.hpp>

#include "../control_page.hpp"

namespace gallery {

class NavigationViewPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "NavigationView",
        .group = "导航",
        .description = "切换导航项，尝试折叠侧栏或缩窄窗口。",
        .code = "NavigationView().searchVisible(true)",
    };

    explicit NavigationViewPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return NavigationView()
            .items({Ref<NavigationItem>(new NavigationItem("收件箱")),
                    Ref<NavigationItem>(new NavigationItem("已发送"))})
            .paneDisplayMode(NavigationViewPaneDisplayMode::Left)
            .openPaneLength(200.0f)
            .selectedIndex(0)
            .content(text("点击左上角按钮折叠面板", Scale::BodyMedium))
            .minWidth(560.0f)
            .minHeight(280.0f);
    }
};

} // namespace gallery
