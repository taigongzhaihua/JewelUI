#pragma once

#include <jewel/ui/controls/card.hpp>

#include "../control_page.hpp"

namespace gallery {

class CardPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Card",
        .group = "布局",
        .description = "演示描边、填充与抬升卡片，以及设置动作后自动开启的交互模式。",
        .sourcePath = "samples/control_gallery/pages/card_page.hpp",
    };

    explicit CardPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<int> activations{0};

    Element card(const char* variant, std::string label) {
        return Card() | Variant << variant
            | Content
                << (Column() | Spacing << 4.0f | Children << Elements{
                        text(std::move(label), Scale::TitleMedium),
                        text("内容自己定尺寸：内边距 + 文字", Scale::BodyMedium),
                    });
    }

    DemoCase interactive() {
        Element body = Column() | Spacing << 6.0f | Children
            << Elements{
                   text("可交互卡片", Scale::TitleMedium),
                   text(bind(activations).map([](int count) {
                       return "已激活 " + std::to_string(count) + " 次";
                   })),
               };
        Element preview = Column() | Spacing << 12.0f
            | Children << Elements{
                  Card() | Variant << "filled"
                      | OnCommand
                          << [this] { activations.set(activations.get() + 1); }
                      | Content << std::move(body),
                  text("默认不可交互；设置 OnCommand 或 OnClick 后自动获得悬停、按下、"
                       "水波纹、键盘空格/回车与焦点反馈。",
                       Scale::BodyMedium),
              };
        return demoCase(
            "自动开启交互模式",
            "Card() | Variant << \"filled\"\n"
            "    | OnCommand << [this] { activations.set(activations.get() + 1); }\n"
            "    | Content << (Column() | Spacing << 6.0f\n"
            "          | Children << Elements{\n"
            "                TextBlock(\"可交互卡片\"),\n"
            "                TextBlock(\"已激活 0 次\"),\n"
            "            })",
            std::move(preview),
            "点击卡片，或聚焦后按空格 / 回车。没有动作、也没有显式打开 Interactive 时，"
            "卡片不进入 Tab 链、不响应指针。");
    }

    std::vector<DemoCase> examples() {
        std::vector<DemoCase> result{interactive()};
        if (everydayDesign()) {
            result.push_back(demoCase("描边卡片", "Card() | Variant << \"outlined\"",
                                      card("outlined", "描边卡片"),
                                      "用贴近背景色的 0.75 DIP 细灰线界定亚克力表面。"));
            result.push_back(demoCase("填充卡片", "Card() | Variant << \"filled\"",
                                      card("filled", "填充卡片"),
                                      "以淡色亚克力容器区分层次，不额外描边。"));
            result.push_back(demoCase("抬升卡片", "Card() | Variant << \"raised\"",
                                      card("raised", "抬升卡片"),
                                      "亚克力表面配中性轻阴影表达更高层级。"));
        } else {
            result.push_back(demoCase("填充卡片", "Card() | Variant << \"filled\"",
                                      card("filled", "填充卡片"), "以容器色区分层次。"));
            result.push_back(demoCase("抬升卡片", "Card() | Variant << \"elevated\"",
                                      card("elevated", "抬升卡片"),
                                      "使用阴影表达更高层级。"));
            result.push_back(demoCase("描边卡片", "Card() | Variant << \"outlined\"",
                                      card("outlined", "描边卡片"),
                                      "用 1 DIP 边框界定内容区域。"));
        }
        return result;
    }
};

} // namespace gallery
