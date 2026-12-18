#pragma once

#include <jewel/ui/controls/toggle_button.hpp>

#include "../control_page.hpp"

namespace gallery {

class ToggleButtonPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ToggleButton",
        .group = "按钮",
        .description = "点击收藏切换选中状态。",
        .code = "ToggleButton(\"收藏\")",
    };

    explicit ToggleButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<bool> favorite{false};

    Element preview() {
        return Row().spacing(12.0f).children({
            Element(ToggleButton("收藏"))
                .withBinding(ToggleButton::IsCheckedKey, bindTwoWay(favorite)),
            Element(ToggleButton("已选")).withProperty(ToggleButton::IsCheckedKey, true),
        });
    }
};

} // namespace gallery
