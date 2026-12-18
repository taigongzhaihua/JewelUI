#pragma once

#include <jewel/ui/controls/check_box.hpp>

#include "../control_page.hpp"

namespace gallery {

class CheckBoxPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "CheckBox",
        .group = "选择",
        .description = "比较两态复选框与三态复选框。",
        .code = "CheckBox(\"接收通知\")",
    };

    explicit CheckBoxPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<CheckBox::CheckState> notify{CheckBox::CheckState::Unchecked};
    Property<CheckBox::CheckState> triState{CheckBox::CheckState::Indeterminate};

    Computed<std::string> caption = computed([this] {
        return std::string(notify.get() == CheckBox::CheckState::Checked ? "已订阅" : "未订阅");
    });

    Element preview() {
        return Row().spacing(16.0f).children({
            Element(CheckBox("接收通知")).withBinding(CheckBox::CheckStateKey, bindTwoWay(notify)),
            Element(CheckBox("三态（不确定）"))
                .withBinding(CheckBox::CheckStateKey, bindTwoWay(triState))
                .withProperty(CheckBox::IsThreeStateKey, true),
            text(bind(caption)),
        });
    }
};

} // namespace gallery
