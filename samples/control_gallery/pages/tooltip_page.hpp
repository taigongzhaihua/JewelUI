#pragma once

#include <jewel/ui/properties.hpp>
#include <jewel/ui/tooltip_service.hpp>

#include "../control_page.hpp"

namespace gallery {

class TooltipPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Tooltip",
        .group = "浮层",
        .description = "演示悬停提示与键盘焦点提示两种触发方式。",
        .sourcePath = "samples/control_gallery/pages/tooltip_page.hpp",
    };

    explicit TooltipPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        using namespace std::chrono_literals;
        return {
            demoCase(
                "悬停提示",
                "using namespace jewel;\n"
                "using namespace jewel::properties;\n"
                "using namespace std::chrono_literals;\n"
                "Element button = Button()\n"
                "    | Text << \"悬停查看提示\"\n"
                "    | TooltipService::Text << \"保存文件（悬停触发）\"\n"
                "    | TooltipService::Placement << PopupPlacement::Above\n"
                "    | TooltipService::ShowDelay << 400ms;",
                Row() | Spacing << 12.0f | Children << Elements{
                    Button()
                        | Text << "悬停查看提示"
                        | TooltipService::Text << "保存文件（悬停触发）"
                        | TooltipService::Placement << PopupPlacement::Above
                        | TooltipService::ShowDelay << 400ms,
                },
                "指针悬停达到延迟后弹出，移开后收起。"),
            demoCase(
                "聚焦提示",
                "using namespace jewel;\n"
                "using namespace jewel::properties;\n"
                "using namespace std::chrono_literals;\n"
                "Element button = Button()\n"
                "    | Text << \"聚焦查看提示\"\n"
                "    | TooltipService::Text << \"键盘焦点提示（2 秒后自动收起）\"\n"
                "    | TooltipService::Placement << PopupPlacement::Right\n"
                "    | TooltipService::Trigger << TooltipTrigger::HoverOrFocus\n"
                "    | TooltipService::ShowDelay << 200ms\n"
                "    | TooltipService::Duration << 2000ms;",
                Row() | Spacing << 12.0f | Children << Elements{
                    Button()
                        | Text << "聚焦查看提示"
                        | TooltipService::Text << "键盘焦点提示（2 秒后自动收起）"
                        | TooltipService::Placement << PopupPlacement::Right
                        | TooltipService::Trigger << TooltipTrigger::HoverOrFocus
                        | TooltipService::ShowDelay << 200ms
                        | TooltipService::Duration << 2000ms,
                },
                "通过 Tab 聚焦按钮同样可以查看提示。"),
        };
    }
};

} // namespace gallery
