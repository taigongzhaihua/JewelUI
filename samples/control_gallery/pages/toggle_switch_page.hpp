#pragma once

#include <jewel/ui/controls/toggle_switch.hpp>
#include <jewel/ui/properties.hpp>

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
                "ToggleSwitch()\n"
                "    | properties::Checked << bindTwoWay(on)",
                Row().spacing(12.0f).children({
                    ToggleSwitch() | properties::Checked << bindTwoWay(on),
                    text(bind(caption)),
                }),
                "点击切换开关并更新绑定值。"),
            demoCase(
                "初始状态",
                "ToggleSwitch() | properties::Checked << false\n"
                "ToggleSwitch() | properties::Checked << true",
                Row().spacing(16.0f).children({
                    ToggleSwitch() | properties::Checked << false,
                    ToggleSwitch() | properties::Checked << true,
                }),
                "由模型决定初始为关或开。"),
            demoCase("禁用状态", "ToggleSwitch()\n"
                                 "    | properties::Checked << true\n"
                                 "    | properties::Enabled << false",
                     Row().spacing(12.0f).children({
                         ToggleSwitch()
                             | properties::Checked << true
                             | properties::Enabled << false,
                     }),
                     "禁用后不响应点击与键盘切换。"),
        };
    }
};

} // namespace gallery
