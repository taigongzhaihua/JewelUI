#pragma once

#include <jewel/ui/controls/expander.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class ExpanderPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Expander",
        .group = "布局",
        .description = "演示展开、收起、向上展开与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/expander_page.hpp",
    };

    explicit ExpanderPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Element makeExpander(bool expanded, ExpanderExpandDirection direction, bool enabled) {
        Element body = Column() | Spacing << (8.0f) | Children << Elements{
            text("内容区由任意元素组成，收起时只折叠宿主，不会卸载内容。", Scale::BodyMedium),
            Button("内容里的按钮")
                | Variant << actionButtonVariant()
                | OnCommand << [] {
                    log(LogLevel::Info, "expander content button clicked");
                },
        };
        return Expander("高级设置", std::move(body))
            | OnExpandedChanged << [](bool open) {
                  log(LogLevel::Info,
                      std::string("expander expanded: ") + (open ? "true" : "false"));
              }
            | IsExpanded << expanded
            | ExpandDirection << direction
            | Enabled << enabled
            | properties::HorizontalAlignment << HorizontalAlignment::Left
            | MinWidth << 480.0f
            | MaxWidth << 480.0f;
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "展开状态",
                "Expander(\"高级设置\", content)\n"
                "    | IsExpanded << true",
                makeExpander(true, ExpanderExpandDirection::Down, true),
                "展开时显示内容宿主。"),
            demoCase(
                "收起状态",
                "Expander(\"高级设置\", content)\n"
                "    | IsExpanded << false",
                makeExpander(false, ExpanderExpandDirection::Down, true),
                "收起时只折叠宿主，内容状态仍然保留。"),
            demoCase(
                "向上展开",
                "Expander(\"高级设置\", content)\n"
                "    | IsExpanded << true\n"
                "    | ExpandDirection << ExpanderExpandDirection::Up",
                makeExpander(true, ExpanderExpandDirection::Up, true),
                "内容展开到标题栏上方。"),
            demoCase(
                "禁用状态",
                "Expander(\"高级设置\", content)\n"
                "    | IsExpanded << true\n"
                "    | Enabled << false",
                makeExpander(true, ExpanderExpandDirection::Down, false),
                "禁用后不能展开或收起。"),
        };
    }
};

} // namespace gallery
