#pragma once

#include <jewel/ui/controls/card.hpp>

#include "../control_page.hpp"

namespace gallery {

class CardPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Card",
        .group = "布局",
        .description = "分别演示描边、填充与抬升三种卡片形态。",
        .sourcePath = "samples/control_gallery/pages/card_page.hpp",
    };

    explicit CardPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Element card(const char* variant, std::string label) {
        Card card;
        card.variant(variant);
        card.content(Column().spacing(4.0f).children({
            text(std::move(label), Scale::TitleMedium),
            text("内容自己定尺寸：内边距 + 文字", Scale::BodyMedium),
        }));
        return Element(std::move(card));
    }

    std::vector<DemoCase> examples() {
        if (everydayDesign()) {
            return {
                demoCase("描边卡片", "Card().variant(\"outlined\")", card("outlined", "描边卡片"),
                         "用 1 DIP 边框界定内容区域。"),
                demoCase("填充卡片", "Card().variant(\"filled\")", card("filled", "填充卡片"),
                         "以容器色区分层次，不额外描边。"),
                demoCase("抬升卡片", "Card().variant(\"raised\")", card("raised", "抬升卡片"),
                         "使用阴影表达更高层级。"),
            };
        }
        return {
            demoCase("填充卡片", "Card().variant(\"filled\")", card("filled", "填充卡片"),
                     "以容器色区分层次。"),
            demoCase("抬升卡片", "Card().variant(\"elevated\")", card("elevated", "抬升卡片"),
                     "使用阴影表达更高层级。"),
            demoCase("描边卡片", "Card().variant(\"outlined\")", card("outlined", "描边卡片"),
                     "用 1 DIP 边框界定内容区域。"),
        };
    }
};

} // namespace gallery
