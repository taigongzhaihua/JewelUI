#pragma once

#include <jewel/ui/controls/chip.hpp>
#include <jewel/ui/tooltip_service.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class ChipPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Chip",
        .group = "按钮",
        .description = "演示辅助芯片、筛选芯片与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/chip_page.hpp",
    };

    explicit ChipPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "辅助芯片",
                "Chip(\"辅助芯片\") | TooltipService::Text << std::string(\"工具提示：指针停留后显示，移开收起\")",
                Row().spacing(12.0f).children({
                    Chip("辅助芯片")
                        | TooltipService::Text << "工具提示：指针停留后显示，移开收起",
                }),
                "辅助芯片用于轻量操作或状态提示。"),
            demoCase(
                "筛选芯片",
                "Chip(\"筛选\")\n"
                "    | properties::Variant << \"filter\"\n"
                "    | properties::IsChecked << false\n"
                "Chip(\"已筛选\")\n"
                "    | properties::Variant << \"filter\"\n"
                "    | properties::IsChecked << true",
                Row().spacing(12.0f).children({
                    Chip("筛选")
                        | properties::Variant << "filter"
                        | properties::IsChecked << false,
                    Chip("已筛选")
                        | properties::Variant << "filter"
                        | properties::IsChecked << true,
                }),
                "filter 变体可以显示未选中与已选中两种形态。"),
            demoCase("禁用状态", "Chip(\"禁用筛选\")\n"
                                 "    | properties::Variant << \"filter\"\n"
                                 "    | properties::Enabled << false",
                     Row().spacing(12.0f).children({
                         Chip("禁用筛选")
                             | properties::Variant << "filter"
                             | properties::Enabled << false,
                     }),
                     "禁用芯片不响应点击。"),
        };
    }
};

} // namespace gallery
