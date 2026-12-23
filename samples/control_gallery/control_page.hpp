#pragma once

#include <jewel/jewel.hpp>
#include <jewel/ui/controls/button.hpp>
#include <jewel/ui/controls/card.hpp>
#include <jewel/ui/controls/dock.hpp>
#include <jewel/ui/controls/expander.hpp>
#include <jewel/ui/controls/page.hpp>
#include <jewel/ui/controls/scroll_viewer.hpp>
#include <jewel/ui/controls/stack.hpp>
#include <jewel/ui/controls/tab_control.hpp>
#include <jewel/ui/controls/tab_item.hpp>
#include <jewel/ui/controls/text_block.hpp>
#include <jewel/ui/controls/toggle_switch.hpp>
#include <jewel/ui/controls/wrap.hpp>
#include <jewel/ui/snackbar_service.hpp>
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
    Binding<std::string> code;
    Element preview;
};

inline DemoCase demoCase(std::string title,
                         std::string code,
                         Element preview,
                         std::string description = {}) {
    return DemoCase{std::move(title), std::move(description), constant(std::move(code)), std::move(preview)};
}

inline DemoCase liveDemo(std::string title, Binding<std::string> code, Element preview,
                         Element options, std::string description) {
    return DemoCase{std::move(title), std::move(description), std::move(code),
        Column().spacing(16.0f).children({std::move(preview), std::move(options)})};
}

inline Element demoSwitch(std::string label, Property<bool>& state) {
    return Row().spacing(8.0f).children({
        ToggleSwitch() | properties::Checked << bindTwoWay(state) | properties::Name << label,
        text(std::move(label), Scale::BodyMedium),
    });
}

inline Font codeFont() {
    return Font::fromFamilies(FontFamilyList{FontFamily::generic(GenericFamily::Monospace),
                                             FontFamily::systemUI()},
                              13.0f);
}

inline Element codeBlock(Binding<std::string> code) {
    Element copy = Button("复制代码") | properties::Variant << subtleButtonVariant()
        | properties::HorizontalAlignment << HorizontalAlignment::Right
        | properties::OnCommand << [code] {
            SnackbarRequest status;
            status.message = copyExampleCode(code.value()) ? "代码已复制" : "复制失败，请检查剪贴板后重试";
            Application::current().snackbarService().show(std::move(status));
        };
    TextBlock snippet;
    snippet.typeScale(Scale::BodySmall).font(codeFont()).wrapping(TextWrapping::Wrap);
    return Expander("查看 C++ 代码", Column().spacing(8.0f).padding(Thickness::all(12.0f)).children({
        std::move(copy),
        std::move(snippet) | properties::Text << std::move(code),
    }));
}

inline Element exampleLayout(const PageInfo& info, std::vector<DemoCase> examples) {
    const std::string url = githubSourceUrl(info.sourcePath);
    Element sourceLink = Button("查看页面源码  ↗")
        | properties::Variant << subtleButtonVariant()
        | TooltipService::Text << url
        | properties::OnCommand << [url] { openExternalUrl(url); };
    Elements cards{
        Column().spacing(8.0f).children({
            text(std::string("控件  /  ") + info.group + "  ·  " +
                 std::to_string(examples.size()) + " 个示例", Scale::LabelLarge),
            Dock().children({
                sourceLink | Dock::Side << DockSide::Right,
                text(std::string(info.name), Scale::HeadlineMedium) | Dock::Side << DockSide::Fill,
            }),
            TextBlock(info.description) | properties::Wrapping << TextWrapping::Wrap,
        }),
    };
    cards.reserve(examples.size() + 1);
    for (DemoCase& example : examples) {
        std::vector<Element> content{
            text(std::to_string(cards.size()) + ".  " + example.title, Scale::TitleMedium),
        };
        if (!example.description.empty()) {
            content.push_back(TextBlock(std::move(example.description))
                              | properties::Wrapping << TextWrapping::Wrap);
        }
        Card previewCard;
        previewCard.variant("filled");
        previewCard.padding(Thickness::all(16.0f));
        previewCard.content(std::move(example.preview));
        content.push_back(Element(std::move(previewCard)));
        content.push_back(codeBlock(std::move(example.code)));
        cards.push_back(Column().spacing(10.0f).children(std::move(content)));
    }

    return ScrollViewer().horizontalScrollBarVisibility(ScrollBarVisibility::Disabled)
        .content(Column()
                     .spacing(28.0f)
                     .padding(Thickness::all(24.0f))
                     .children(std::move(cards)));
}

} // namespace gallery
