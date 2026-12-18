#pragma once

#include <jewel/ui/controls/text_block.hpp>

#include "../control_page.hpp"

namespace gallery {

class TextBlockPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "TextBlock",
        .group = "媒体",
        .description = "比较主题的标题、正文和标签字号。",
        .code = "TextBlock(\"JewelUI\")",
    };

    explicit TextBlockPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return Column().spacing(16.0f).children({
            text("TitleLarge", Scale::TitleLarge),
            text("BodyMedium — 行高与字距来自主题", Scale::BodyMedium),
            text("LabelSmall 说明文字", Scale::LabelSmall),
        });
    }
};

} // namespace gallery
