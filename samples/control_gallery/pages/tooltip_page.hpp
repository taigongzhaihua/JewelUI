#pragma once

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
                "Element(Button(\"悬停查看提示\"))\n"
                "    .withProperty(TooltipService::TextKey, std::string(\"保存文件（悬停触发）\"))\n"
                "    .withProperty(TooltipService::PlacementKey, PopupPlacement::Above)\n"
                "    .withProperty(TooltipService::ShowDelayKey, std::chrono::milliseconds(400))",
                Row().spacing(12.0f).children({
                    Element(Button("悬停查看提示"))
                        .withProperty(TooltipService::TextKey, std::string("保存文件（悬停触发）"))
                        .withProperty(TooltipService::PlacementKey, PopupPlacement::Above)
                        .withProperty(TooltipService::ShowDelayKey, std::chrono::milliseconds(400)),
                }),
                "指针悬停达到延迟后弹出，移开后收起。"),
            demoCase(
                "聚焦提示",
                "Element(Button(\"聚焦查看提示\"))\n"
                "    .withProperty(TooltipService::TextKey, std::string(\"键盘焦点提示（2 秒后自动收起）\"))\n"
                "    .withProperty(TooltipService::PlacementKey, PopupPlacement::Right)\n"
                "    .withProperty(TooltipService::TriggerKey, TooltipTrigger::HoverOrFocus)\n"
                "    .withProperty(TooltipService::ShowDelayKey, std::chrono::milliseconds(200))\n"
                "    .withProperty(TooltipService::DurationKey, std::chrono::milliseconds(2000))",
                Row().spacing(12.0f).children({
                    Element(Button("聚焦查看提示"))
                        .withProperty(TooltipService::TextKey, std::string("键盘焦点提示（2 秒后自动收起）"))
                        .withProperty(TooltipService::PlacementKey, PopupPlacement::Right)
                        .withProperty(TooltipService::TriggerKey, TooltipTrigger::HoverOrFocus)
                        .withProperty(TooltipService::ShowDelayKey, std::chrono::milliseconds(200))
                        .withProperty(TooltipService::DurationKey, std::chrono::milliseconds(2000)),
                }),
                "通过 Tab 聚焦按钮同样可以查看提示。"),
        };
    }
};

} // namespace gallery
