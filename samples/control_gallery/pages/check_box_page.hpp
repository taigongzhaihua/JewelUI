#pragma once

#include <jewel/ui/controls/check_box.hpp>

#include "../control_page.hpp"

namespace gallery {

class CheckBoxPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "CheckBox",
        .group = "选择",
        .description = "演示两态复选、三态复选与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/check_box_page.hpp",
    };

    explicit CheckBoxPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<CheckBox::CheckState> notify{CheckBox::CheckState::Unchecked};
    Property<CheckBox::CheckState> triState{CheckBox::CheckState::Indeterminate};

    Computed<std::string> caption = computed([this] {
        return std::string(notify.get() == CheckBox::CheckState::Checked ? "已订阅" : "未订阅");
    });

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "两态复选",
                "Element(CheckBox(\"接收通知\"))\n"
                "    .withBinding(CheckBox::CheckStateProperty, bindTwoWay(notify))",
                Row().spacing(16.0f).children({
                    Element(CheckBox("接收通知"))
                        .withBinding(CheckBox::CheckStateProperty, bindTwoWay(notify)),
                    text(bind(caption)),
                }),
                "在未选中与选中之间切换，并写回状态属性。"),
            demoCase(
                "三态复选",
                "Element(CheckBox(\"三态（不确定）\"))\n"
                "    .withBinding(CheckBox::CheckStateProperty, bindTwoWay(triState))\n"
                "    .withProperty(CheckBox::IsThreeStateProperty, true)",
                Row().spacing(16.0f).children({
                    Element(CheckBox("三态（不确定）"))
                        .withBinding(CheckBox::CheckStateProperty, bindTwoWay(triState))
                        .withProperty(CheckBox::IsThreeStateProperty, true),
                }),
                "IsThreeState 开启后可在未选、不确定与选中之间循环。"),
            demoCase(
                "禁用状态",
                "Element(CheckBox(\"已选中但禁用\"))\n"
                "    .withProperty(CheckBox::CheckStateProperty, CheckBox::CheckState::Checked)\n"
                "    .withProperty(Control::EnabledProperty, false)",
                Row().spacing(16.0f).children({
                    Element(CheckBox("已选中但禁用"))
                        .withProperty(CheckBox::CheckStateProperty, CheckBox::CheckState::Checked)
                        .withProperty(Control::EnabledProperty, false),
                }),
                "禁用后保留显示状态，但不响应点击。"),
        };
    }
};

} // namespace gallery
