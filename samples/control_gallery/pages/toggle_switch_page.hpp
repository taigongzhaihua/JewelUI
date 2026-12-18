#pragma once

#include <jewel/ui/controls/toggle_switch.hpp>

#include "../control_page.hpp"

namespace gallery {

class ToggleSwitchPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ToggleSwitch",
        .group = "选择",
        .description = "切换开关并观察绑定值。",
        .code = "ToggleSwitch()",
    };

    explicit ToggleSwitchPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<bool> on{true};

    Computed<std::string> caption =
        computed([this] { return std::string(on.get() ? "开关：开" : "开关：关"); });

    Element preview() {
        return Row().spacing(12.0f).children({
            Element(ToggleSwitch()).withBinding(ToggleSwitch::CheckedKey, bindTwoWay(on)),
            text(bind(caption)),
        });
    }
};

} // namespace gallery
