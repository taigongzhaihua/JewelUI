#pragma once

#include <jewel/ui/controls/toggle_button.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class ToggleButtonPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "ToggleButton",
        .group = "按钮",
        .description = "让按钮记住收藏、置顶等开关状态。只需执行一次操作时，用 Button。",
        .sourcePath = "samples/control_gallery/pages/toggle_button_page.hpp",
    };

    explicit ToggleButtonPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<bool> favorite{false};

    Property<bool> editable{true};

    std::vector<DemoCase> examples() {
        auto code = bind(editable).map([](bool enabled) {
            return std::string("Element bookmark(Property<bool>& favorite) {\n"
                               "    return ToggleButton(\"收藏\")\n"
                               "        | IsChecked << bindTwoWay(favorite)\n"
                               "        | Enabled << ") + (enabled ? "true" : "false") + ";\n}";
        });
        return {
            liveDemo("让按钮和模型互相更新", std::move(code),
                Row() | Spacing << (16.0f) | Children << Elements{
                    ToggleButton("收藏") | IsChecked << bindTwoWay(favorite)
                        | Enabled << bind(editable),
                    text(bind(favorite).map([](bool value) {
                        return std::string(value ? "已收藏" : "未收藏");
                    })),
                    action("从模型清除", [this] { favorite.set(false); }),
                },
                demoSwitch("允许点击收藏", editable),
                "先收藏，再关闭开关。按钮仍保持选中。点击从模型清除，观察禁用的按钮如何跟随模型更新。"),
            demoCase("只设置初始值", "ToggleButton(\"置顶\") | IsChecked << true",
                Row() | Children << Elements{ToggleButton("置顶") | IsChecked << true},
                "直接传入 true 只设置初始状态。点击仍可取消置顶，但不会写回外部属性。"),
        };
    }
};

} // namespace gallery
