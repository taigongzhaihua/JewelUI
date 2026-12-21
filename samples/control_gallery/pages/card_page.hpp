#pragma once

#include <jewel/ui/controls/card.hpp>

#include "../control_page.hpp"

namespace gallery {

class CardPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Card",
        .group = "布局",
        .description = everydayDesign() ? "比较描边、填充与抬升卡片。"
                                        : "比较填充、抬升与描边卡片。",
        .code = everydayDesign() ? "Card().variant(\"raised\")"
                                 : "Card().variant(\"outlined\")",
    };

    explicit CardPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        const auto cardOf = [](const char* style, std::string label) {
            Card card;
            card.variant(style);

            card.content(Column().spacing(4.0f).children({
                text(std::move(label), Scale::TitleMedium),
                text("内容自己定尺寸：内边距 + 文字", Scale::BodyMedium),
            }));
            return Element(std::move(card));
        };
        if (everydayDesign()) {
            return Row().spacing(12.0f).children({
                cardOf("outlined", "描边卡片"),
                cardOf("filled", "填充卡片"),
                cardOf("raised", "抬升卡片"),
            });
        }
        return Row().spacing(12.0f).children({
            cardOf("filled", "填充卡片"),
            cardOf("elevated", "抬升卡片"),
            cardOf("outlined", "描边卡片"),
        });
    }
};

} // namespace gallery
