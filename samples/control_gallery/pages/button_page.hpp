#pragma once

#include <jewel/ui/controls/button.hpp>

#include "../control_page.hpp"

namespace gallery {

class ButtonPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Button",
        .group = "按钮",
        .description = everydayDesign()
                           ? "对比主按钮、次级、描边与危险按钮样式，点击查看计数。"
                           : "对比五种按钮样式，点击确定查看计数。",
        .code = everydayDesign() ? "Button(\"保存\").variant(\"primary\")"
                                 : "Button(\"保存\").variant(\"tonal\")",
    };

    explicit ButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<int> clicks{0};

    Element preview() {
        const auto button = [this](const char* label, const char* variant) {
            return Element(Button(label).variant(variant)).withCommand(Command([this] {
                clicks.set(clicks.get() + 1);
            }));
        };
        std::vector<Element> buttons;
        if (everydayDesign()) {
            buttons = {
                button("标准", ""),
                button("主要", "primary"),
                button("弱化", "subtle"),
                button("描边", "outline"),
                button("危险", "danger"),
            };
        } else {
            buttons = {
                button("确定", "filled"),
                button("色调", "tonal"),
                button("轮廓", "outlined"),
                button("文字", "text"),
                button("抬升", "elevated"),
            };
        }
        buttons.push_back(Element(Button("不可用").enabled(false)));
        return Column().spacing(16.0f).children({
            Row().spacing(12.0f).children(std::move(buttons)),
            text(bind(clicks).map([](int count) {
                return "已点击 " + std::to_string(count) + " 次";
            })),
        });
    }
};

} // namespace gallery
