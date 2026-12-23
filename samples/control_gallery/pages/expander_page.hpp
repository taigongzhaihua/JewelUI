#pragma once

#include <jewel/ui/controls/expander.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class ExpanderPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Expander",
        .group = "布局",
        .description = "演示展开、收起、向上展开与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/expander_page.hpp",
    };

    explicit ExpanderPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Element makeExpander(bool expanded, ExpanderExpandDirection direction, bool enabled) {
        Element body = Column().spacing(8.0f).children({
            text("内容区由任意元素组成，收起时只折叠宿主，不会卸载内容。", Scale::BodyMedium),
            Button("内容里的按钮")
                | properties::Variant << actionButtonVariant()
                | properties::OnCommand << [] {
                    log(LogLevel::Info, "expander content button clicked");
                },
        });
        Expander expander("高级设置", std::move(body));
        expander.onExpandedChanged([](bool open) {
            log(LogLevel::Info, std::string("expander expanded: ") + (open ? "true" : "false"));
        });
        return std::move(expander)
            | properties::IsExpanded << expanded
            | properties::ExpandDirection << direction
            | properties::Enabled << enabled
            | properties::HorizontalAlignment << HorizontalAlignment::Left
            | properties::MinWidth << 480.0f
            | properties::MaxWidth << 480.0f;
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "展开状态",
                "Expander(\"高级设置\", content)\n"
                "    | properties::IsExpanded << true",
                makeExpander(true, ExpanderExpandDirection::Down, true),
                "展开时显示内容宿主。"),
            demoCase(
                "收起状态",
                "Expander(\"高级设置\", content)\n"
                "    | properties::IsExpanded << false",
                makeExpander(false, ExpanderExpandDirection::Down, true),
                "收起时只折叠宿主，内容状态仍然保留。"),
            demoCase(
                "向上展开",
                "Expander(\"高级设置\", content)\n"
                "    | properties::IsExpanded << true\n"
                "    | properties::ExpandDirection << ExpanderExpandDirection::Up",
                makeExpander(true, ExpanderExpandDirection::Up, true),
                "内容展开到标题栏上方。"),
            demoCase(
                "禁用状态",
                "Expander(\"高级设置\", content)\n"
                "    | properties::IsExpanded << true\n"
                "    | properties::Enabled << false",
                makeExpander(true, ExpanderExpandDirection::Down, false),
                "禁用后不能展开或收起。"),
        };
    }
};

} // namespace gallery
