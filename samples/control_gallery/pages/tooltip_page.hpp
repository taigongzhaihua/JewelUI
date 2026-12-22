#pragma once

#include <jewel/ui/controls/tooltip.hpp>
#include <jewel/ui/tooltip_service.hpp>

#include "../control_page.hpp"

namespace gallery {

class TooltipPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Tooltip",
        .group = "浮层",
        .description = "演示悬停提示与键盘焦点提示两种触发方式。",
        .sourcePath = "samples/control_gallery/pages/tooltip_page.hpp",
    };

    explicit TooltipPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "悬停提示",
                "TooltipService::attach(\n"
                "    Element(Button(\"悬停查看提示\")),\n"
                "    TooltipOptions{\n"
                "        .text = \"保存文件（悬停触发）\",\n"
                "        .placement = PopupPlacement::Above,\n"
                "        .trigger = TooltipTrigger::Hover,\n"
                "        .showDelay = std::chrono::milliseconds(400),\n"
                "    })",
                Row().spacing(12.0f).children({
                    TooltipService::attach(
                        Element(Button("悬停查看提示")),
                        TooltipOptions{.text = "保存文件（悬停触发）",
                                       .placement = PopupPlacement::Above,
                                       .trigger = TooltipTrigger::Hover,
                                       .showDelay = std::chrono::milliseconds(400)}),
                }),
                "指针悬停达到延迟后弹出，移开后收起。"),
            demoCase(
                "聚焦提示",
                "TooltipService::attach(\n"
                "    Element(Button(\"聚焦查看提示\")),\n"
                "    TooltipOptions{\n"
                "        .text = \"键盘焦点提示（2 秒后自动收起）\",\n"
                "        .placement = PopupPlacement::Right,\n"
                "        .trigger = TooltipTrigger::HoverOrFocus,\n"
                "        .duration = std::chrono::milliseconds(2000),\n"
                "    })",
                Row().spacing(12.0f).children({
                    TooltipService::attach(
                        Element(Button("聚焦查看提示")),
                        TooltipOptions{.text = "键盘焦点提示（2 秒后自动收起）",
                                       .placement = PopupPlacement::Right,
                                       .trigger = TooltipTrigger::HoverOrFocus,
                                       .showDelay = std::chrono::milliseconds(200),
                                       .duration = std::chrono::milliseconds(2000)}),
                }),
                "通过 Tab 聚焦按钮同样可以查看提示。"),
        };
    }
};

} // namespace gallery
