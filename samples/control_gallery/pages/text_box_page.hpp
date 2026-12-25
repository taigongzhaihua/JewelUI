#pragma once

#include <jewel/ui/controls/text_box.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class TextBoxPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "TextBox",
        .group = "输入",
        .description = "输入和编辑文本。用双向绑定保存草稿，用占位符提示用户输入内容。",
        .sourcePath = "samples/control_gallery/pages/text_box_page.hpp",
    };

    explicit TextBoxPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, {editor(), multiline(), disabled()}));
    }

private:
    Property<std::string> draft{std::string("我的第一份草稿")};
    Property<bool> alternate{false};

    static auto field() {
        return TextBox() | MinWidth << 360.0f | MaxWidth << 360.0f
            | properties::HorizontalAlignment << HorizontalAlignment::Left;
    }

    DemoCase editor() {
        auto variant = bind(alternate).map([](bool on) {
            return on ? alternateFieldVariant() : std::string{};
        });
        auto code = variant.map([](const std::string& style) {
            return "Element editor(Property<std::string>& draft) {\n"
                   "    return TextBox()\n"
                   "        | Placeholder << \"输入草稿标题\"\n"
                   "        | Variant << \"" + style + "\"\n"
                   "        | Text << bindTwoWay(draft);\n"
                   "}";
        });
        return liveDemo("让输入框和模型保持同步", std::move(code),
            Column() | Spacing << (12.0f) | Children << Elements{
                field() | Placeholder << "输入草稿标题"
                    | Variant << variant | Text << bindTwoWay(draft),
                TextBlock() | Wrapping << TextWrapping::Wrap
                    | Text << bind(draft).map([](const std::string& value) {
                        return "模型中的标题：" + (value.empty() ? std::string("（空）") : value);
                    }),
                Button("清空草稿") | Variant << subtleButtonVariant()
                    | properties::HorizontalAlignment << HorizontalAlignment::Left
                    | OnCommand << [this] { draft.set({}); },
            },
            demoSwitch("使用" + alternateFieldLabel(), alternate),
            "输入标题，观察模型文字同步变化。清空草稿后出现的是 Placeholder，不是模型值。"
            "切换外观并展开代码，比较 Variant 的取值。");
    }

    DemoCase multiline() {
        return demoCase("区分换行与自动折行",
            "using namespace jewel;\nusing namespace jewel::properties;\n"
            "Element notes = TextBox()\n"
            "    | Placeholder << \"输入多行备注\"\n"
            "    | AcceptsReturn << true\n"
            "    | Wrapping << TextWrapping::Wrap\n"
            "    | MaxWidth << 360.0f | MaxHeight << 96.0f;",
            field() | Placeholder << "输入多行备注"
                | AcceptsReturn << true | Wrapping << TextWrapping::Wrap
                | MaxHeight << 96.0f,
            "按回车插入换行，再输入较长的一行。AcceptsReturn 控制回车，Wrapping 决定文字到达边界后如何显示。");
    }

    DemoCase disabled() {
        return demoCase("禁用输入",
            "Element locked = TextBox()\n"
            "    | Text << \"暂不可编辑\"\n"
            "    | Enabled << false;",
            field() | Text << "暂不可编辑" | Enabled << false,
            "禁用后不再接受指针和键盘输入。只需展示文字时，优先使用 TextBlock。");
    }
};

} // namespace gallery
