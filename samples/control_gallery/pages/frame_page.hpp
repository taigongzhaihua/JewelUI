#pragma once

#include <jewel/ui/controls/frame.hpp>

#include "../control_page.hpp"
#include "tab_control_page.hpp"

namespace gallery {

class FramePage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Frame",
        .group = "导航",
        .description = "演示页面导航与历史后退/前进。",
        .sourcePath = "samples/control_gallery/pages/frame_page.hpp",
    };

    explicit FramePage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "打开目标页面",
                "frame()->navigateTo<TabControlPage>();",
                Row() | Spacing << (12.0f) | Children << Elements{
                    action("打开 TabControl", [this] { frame()->navigateTo<TabControlPage>(); }),
                    text("点击后由外层 Frame 切换到 TabControl 页面。", Scale::BodyMedium),
                },
                "Frame 保存历史并将新页面压入后退栈。"),
            demoCase(
                "历史后退与前进",
                "frame()->goBack();\n"
                "frame()->goForward();",
                Row() | Spacing << (12.0f) | Children << Elements{
                    action("后退", [this] {
                        if (frame() != nullptr) {
                            frame()->goBack();
                        }
                    }),
                    action("前进", [this] {
                        if (frame() != nullptr) {
                            frame()->goForward();
                        }
                    }),
                },
                "导航后可用 goBack/goForward 在历史页面间往返。"),
        };
    }
};

} // namespace gallery
