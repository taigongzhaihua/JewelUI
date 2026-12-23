#pragma once

#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class ButtonPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Button",
        .group = "按钮",
        .description = "按钮执行一次操作，例如保存或提交。需要记住开关状态时，改用 ToggleButton。",
        .sourcePath = "samples/control_gallery/pages/button_page.hpp",
    };

    explicit ButtonPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, {counter(), variants()}));
    }

private:
    Property<int> clicks{0};
    Property<bool> interactive{true};

    DemoCase counter() {
        const std::string variant = everydayDesign() ? "primary" : "filled";
        auto code = bind(interactive).map([variant](bool enabled) {
            return "jewel::Element counter(jewel::Property<int>& clicks) {\n"
                   "    using namespace jewel::properties;\n"
                   "    return jewel::Button(\"计数 +1\")\n"
                   "        | Variant << \"" + variant + "\"\n"
                   "        | Enabled << " + (enabled ? "true" : "false") + "\n"
                   "        | OnCommand << [&clicks] { clicks.set(clicks.get() + 1); };\n"
                   "}";
        });
        return liveDemo("用命令响应点击", std::move(code),
            Row().spacing(16.0f).children({
                Button("计数 +1") | properties::Variant << variant
                    | properties::Enabled << bind(interactive)
                    | properties::OnCommand << [this] { clicks.set(clicks.get() + 1); },
                text(bind(clicks).map([](int n) { return "已点击 " + std::to_string(n) + " 次"; })),
                Button("清零") | properties::Variant << subtleButtonVariant()
                    | properties::OnCommand << [this] { clicks.set(0); },
            }),
            demoSwitch("启用计数按钮", interactive),
            "点击或聚焦后按空格。关闭开关再试：Enabled 会阻止命令执行，但不会清空计数。"
            "展开代码观察参数变化；传入的 clicks 需要比按钮活得更久。");
    }

    DemoCase variants() {
        Elements buttons;
        std::string code = "using namespace jewel;\nElement actions = Wrap() | properties::Spacing << 12.0f\n"
                           "    | properties::Children << Elements{\n";
        const auto add = [&](std::string label, std::string variant) {
            buttons.push_back(Button(label) | properties::Variant << variant);
            code += "        Button(\"" + label + "\") | properties::Variant << \"" + variant + "\",\n";
        };
        if (everydayDesign()) {
            add("标准", "");
            add("主要", "primary");
            add("弱化", "subtle");
            add("描边", "outline");
            add("危险", "danger");
        } else {
            add("填充", "filled");
            add("色调", "tonal");
            add("轮廓", "outlined");
            add("文字", "text");
            add("抬升", "elevated");
        }
        code += "    };";
        return demoCase("选择视觉强调级别", std::move(code),
            Wrap().spacing(12.0f).lineSpacing(8.0f).children(std::move(buttons)),
            "把最醒目的样式留给主要操作。这里仅比较当前设计包提供的样式，没有绑定业务命令。");
    }
};

} // namespace gallery
