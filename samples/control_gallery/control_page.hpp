#pragma once

#include <jewel/jewel.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/card.hpp>
#include <jewel/ui/controls/dock.hpp>
#include <jewel/ui/controls/page.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/tab_control.hpp>
#include <jewel/ui/controls/tab_item.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/tooltip_service.hpp>
#include <jewel/text/font.hpp>
#include <jewel/ui/properties.hpp>

#include "source_link.hpp"

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gallery {

using namespace jewel;
using Scale = style::TypeScale;

/// 当前画廊运行在 Everyday 默认设计包还是 MD3 备选包。
constexpr bool everydayDesign() noexcept {
#if defined(JEWEL_DESIGN_IS_EVERYDAY)
    return true;
#else
    return false;
#endif
}

inline std::string actionButtonVariant() {
    return everydayDesign() ? std::string{} : std::string("tonal");
}

inline std::string subtleButtonVariant() {
    return everydayDesign() ? std::string("subtle") : std::string("text");
}

inline std::string alternateFieldVariant() {
    return everydayDesign() ? std::string("subtle") : std::string("outlined");
}

inline std::string alternateFieldLabel() {
    return everydayDesign() ? std::string("次级变体 Subtle") : std::string("描边变体 Outlined");
}

inline Element text(std::string value, Scale scale) {
    return TextBlock(std::move(value))
        .typeScale(scale)
        .horizontalAlignment(HorizontalAlignment::Left)
        .verticalAlignment(VerticalAlignment::Center);
}

inline Element text(Binding<std::string> value, Scale scale = Scale::BodyMedium) {
    return text(std::string{}, scale) | jewel::as<jewel::TextBlock> | properties::Text << std::move(value);
}

inline Element action(std::string label, std::function<void()> handler) {
    return Button(std::move(label)) | properties::Variant << actionButtonVariant()
        | properties::OnCommand << std::move(handler);
}

inline Element page(std::string title, Element content) {
    return Page().title(std::move(title)).children({std::move(content)});
}

inline Element demoTab(std::string header, Element content) {
    return TabItem(std::move(header)).page(std::move(content));
}

inline Element demoPage(std::string title, std::string body) {
    return Page()
        .title(std::move(title))
        .padding(Thickness::all(16.0f))
        .children({text(std::move(body), Scale::BodyMedium)});
}

struct PageInfo {
    std::string_view name;
    const char* group;
    const char* description;
    const char* sourcePath;
};

struct DemoCase {
    std::string title;
    std::string description;
    std::string code;
    Element preview;
};

inline DemoCase demoCase(std::string title,
                         std::string code,
                         Element preview,
                         std::string description = {}) {
    return DemoCase{std::move(title), std::move(description), std::move(code), std::move(preview)};
}

inline Font codeFont() {
    return Font::fromFamilies(FontFamilyList{FontFamily::generic(GenericFamily::Monospace),
                                             FontFamily::systemUI()},
                              13.0f);
}

inline Element codeBlock(std::string code) {
    std::vector<Element> lines;
    std::size_t start = 0;
    while (start <= code.size()) {
        const std::size_t end = code.find('\n', start);
        std::string line = code.substr(start, end == std::string::npos ? end : end - start);
        TextBlock block(std::move(line));
        block.typeScale(Scale::BodySmall)
            .font(codeFont())
            .wrapping(TextWrapping::Wrap)
            .horizontalAlignment(HorizontalAlignment::Left);
        lines.push_back(Element(std::move(block)));
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    Card card;
    card.variant("filled");
    card.padding(Thickness::all(12.0f));
    card.content(Column().spacing(2.0f).children(std::move(lines)));
    return Element(std::move(card));
}

inline Element exampleLayout(const PageInfo& info, std::vector<DemoCase> examples) {
    const std::string url = githubSourceUrl(info.sourcePath);
    Element sourceLink = Button("在 GitHub 查看源码")
        | properties::Variant << subtleButtonVariant()
        | TooltipService::Text << url
        | properties::OnCommand << [url] { openExternalUrl(url); };
    Element header = Column()
                         .spacing(8.0f)
                         .padding(Thickness::all(24.0f))
                         .children({
                             text(std::string("控件  /  ") + info.group, Scale::BodySmall),
                             Row().spacing(12.0f).children({
                                 text(std::string(info.name), Scale::HeadlineMedium),
                                 std::move(sourceLink),
                             }),
                             text(info.description, Scale::BodyMedium),
                         });

    std::vector<Element> cards;
    cards.reserve(examples.size());
    for (DemoCase& example : examples) {
        std::vector<Element> content{
            text(std::move(example.title), Scale::TitleMedium),
        };
        if (!example.description.empty()) {
            content.push_back(text(std::move(example.description), Scale::BodySmall));
        }
        Card previewCard;
        previewCard.variant("filled");
        previewCard.padding(Thickness::all(16.0f));
        previewCard.content(std::move(example.preview));
        content.push_back(Element(std::move(previewCard)));
        content.push_back(codeBlock(std::move(example.code)));
        Card caseCard;
        caseCard.variant("outlined");
        caseCard.padding(Thickness::all(18.0f));
        caseCard.content(Column().spacing(12.0f).children(std::move(content)));
        cards.push_back(Element(std::move(caseCard)));
    }

    ScrollViewer scroll;
    scroll.horizontalScrollBarVisibility(ScrollBarVisibility::Disabled)
        .content(Column()
                     .spacing(16.0f)
                     .padding(Thickness::all(24.0f))
                     .children(std::move(cards)));
    return Dock().children({
        Dock::dock(std::move(header), DockSide::Top),
        Dock::dock(std::move(scroll), DockSide::Fill),
    });
}

} // namespace gallery
