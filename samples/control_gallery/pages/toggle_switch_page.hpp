#pragma once

#include <jewel/ui/controls/toggle_switch.hpp>

#include "../control_page.hpp"

namespace gallery {

class ToggleSwitchPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ToggleSwitch",
        .group = "选择",
        .description = "演示双向绑定、初始开关状态与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/toggle_switch_page.hpp",
    };

    explicit ToggleSwitchPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<bool> on{true};

    Computed<std::string> caption =
        computed([this] { return std::string(on.get() ? "开关：开" : "开关：关"); });

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "双向绑定",
                "Element(ToggleSwitch())\n"
                "    .withBinding(ToggleSwitch::CheckedProperty, bindTwoWay(on))",
                Row().spacing(12.0f).children({
                    Element(ToggleSwitch()).withBinding(ToggleSwitch::CheckedProperty, bindTwoWay(on)),
                    text(bind(caption)),
                }),
                "点击切换开关并更新绑定值。"),
            demoCase(
                "初始状态",
                "Element(ToggleSwitch()).withProperty(ToggleSwitch::CheckedProperty, false)\n"
                "Element(ToggleSwitch()).withProperty(ToggleSwitch::CheckedProperty, true)",
                Row().spacing(16.0f).children({
                    Element(ToggleSwitch()).withProperty(ToggleSwitch::CheckedProperty, false),
                    Element(ToggleSwitch()).withProperty(ToggleSwitch::CheckedProperty, true),
                }),
                "由模型决定初始为关或开。"),
            demoCase("禁用状态", "Element(ToggleSwitch())\n"
                                 "    .withProperty(ToggleSwitch::CheckedProperty, true)\n"
                                 "    .withProperty(Control::EnabledProperty, false)",
                     Row().spacing(12.0f).children({
                         Element(ToggleSwitch())
                             .withProperty(ToggleSwitch::CheckedProperty, true)
                             .withProperty(Control::EnabledProperty, false),
                     }),
                     "禁用后不响应点击与键盘切换。"),
        };
    }
};

} // namespace gallery
