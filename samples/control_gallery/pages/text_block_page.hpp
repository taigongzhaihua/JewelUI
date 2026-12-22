#pragma once

#include <jewel/ui/controls/text_block.hpp>

#include "../control_page.hpp"

namespace gallery {

class TextBlockPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "TextBlock",
        .group = "媒体",
        .description = "演示主题字号阶梯、装饰线与截断。",
        .sourcePath = "samples/control_gallery/pages/text_block_page.hpp",
    };

    explicit TextBlockPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        TextBlock deleted("原价 ¥199");
        deleted.typeScale(Scale::BodyLarge).decorations(
            {TextDecoration{.line = TextDecorationLine::Strikethrough}});
        TextBlock truncated(
            "这是一段很长的说明文字，用于演示文本超出最大行数后按字符截断并追加省略号。");
        truncated.typeScale(Scale::BodyMedium)
            .wrapping(TextWrapping::Wrap)
            .maxLines(2)
            .trimming(TextTrimming::CharacterEllipsis)
            .maxWidth(220.0f)
            .horizontalAlignment(HorizontalAlignment::Left);
        return {
            demoCase(
                "主题字号阶梯",
                "TextBlock(\"TitleLarge\").typeScale(Scale::TitleLarge)\n"
                "TextBlock(\"BodyMedium\").typeScale(Scale::BodyMedium)\n"
                "TextBlock(\"LabelSmall\").typeScale(Scale::LabelSmall)",
                Column().spacing(16.0f).children({
                    text("TitleLarge", Scale::TitleLarge),
                    text("BodyMedium — 行高与字距来自主题", Scale::BodyMedium),
                    text("LabelSmall 说明文字", Scale::LabelSmall),
                }),
                "使用主题字号令牌，深浅主题自动更新颜色与排版。"),
            demoCase(
                "装饰线",
                "TextBlock(\"原价 ¥199\")\n"
                "    .typeScale(Scale::BodyLarge)\n"
                "    .decorations({TextDecoration{\n"
                "        .line = TextDecorationLine::Strikethrough}})",
                Row().spacing(12.0f).children({
                    text("现价 ¥99", Scale::BodyLarge),
                    Element(std::move(deleted)),
                }),
                "支持下划线、删除线与上划线。"),
            demoCase(
                "多行截断",
                "TextBlock(\"很长的说明文字…\")\n"
                "    .maxLines(2)\n"
                "    .trimming(TextTrimming::CharacterEllipsis)\n"
                "    .maxWidth(220.0f)",
                Element(std::move(truncated)),
                "限制最大行数后以省略号收尾。"),
        };
    }
};

} // namespace gallery
