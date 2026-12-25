#pragma once

#include <jewel/ui/controls/text_block.hpp>

#include "../control_page.hpp"

namespace gallery {

class TextBlockPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "TextBlock",
        .group = "媒体",
        .description = "演示主题字号阶梯、装饰线与截断。",
        .sourcePath = "samples/control_gallery/pages/text_block_page.hpp",
    };

    explicit TextBlockPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        Element deleted = TextBlock("原价 ¥199") | properties::TypeScale << Scale::BodyLarge
            | Decorations
                << std::vector<TextDecoration>{
                       TextDecoration{.line = TextDecorationLine::Strikethrough}};
        Element truncated = TextBlock(
            "这是一段很长的说明文字，用于演示文本超出最大行数后按字符截断并追加省略号。")
            | properties::TypeScale << Scale::BodyMedium
            | Wrapping << TextWrapping::Wrap | MaxLines << 2u
            | Trimming << TextTrimming::CharacterEllipsis
            | MaxWidth << 220.0f
            | properties::HorizontalAlignment << HorizontalAlignment::Left;
        return {
            demoCase(
                "主题字号阶梯",
                "TextBlock(\"TitleLarge\") | properties::TypeScale << Scale::TitleLarge\n"
                "TextBlock(\"BodyMedium\") | properties::TypeScale << Scale::BodyMedium\n"
                "TextBlock(\"LabelSmall\") | properties::TypeScale << Scale::LabelSmall",
                Column() | Spacing << 16.0f | Children << Elements{
                    text("TitleLarge", Scale::TitleLarge),
                    text("BodyMedium — 行高与字距来自主题", Scale::BodyMedium),
                    text("LabelSmall 说明文字", Scale::LabelSmall),
                },
                "使用主题字号令牌，深浅主题自动更新颜色与排版。"),
            demoCase(
                "装饰线",
                "TextBlock(\"原价 ¥199\") | properties::TypeScale << Scale::BodyLarge\n"
                "    | Decorations << std::vector<TextDecoration>{\n"
                "          TextDecoration{.line = TextDecorationLine::Strikethrough}}",
                Row() | Spacing << 12.0f | Children << Elements{
                    text("现价 ¥99", Scale::BodyLarge),
                    std::move(deleted),
                },
                "支持下划线、删除线与上划线。"),
            demoCase(
                "多行截断",
                "TextBlock(\"很长的说明文字…\") | MaxLines << 2u\n"
                "    | Trimming << TextTrimming::CharacterEllipsis\n"
                "    | MaxWidth << 220.0f",
                std::move(truncated),
                "限制最大行数后以省略号收尾。"),
        };
    }
};

} // namespace gallery
