#pragma once

#include <jewel/jewel.hpp>
#include <jewel/ui/controls/border.hpp>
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
using namespace jewel::properties;
using Scale = style::TypeScale;

using ThemeApplyHandler = std::function<void(const Theme&)>;

inline ThemeApplyHandler& galleryThemeHandler() {
    static ThemeApplyHandler handler;
    return handler;
}

inline void applyGalleryTheme(const Theme& theme) {
    if (ThemeApplyHandler& handler = galleryThemeHandler()) {
        handler(theme);
    } else {
        Application::current().setTheme(theme);
    }
}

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
    return TextBlock(std::move(value)) | properties::TypeScale << scale
        | properties::HorizontalAlignment << HorizontalAlignment::Left
        | properties::VerticalAlignment << VerticalAlignment::Center;
}

inline Element text(Binding<std::string> value, Scale scale = Scale::BodyMedium) {
    return text(std::string{}, scale) | jewel::as<jewel::TextBlock> | Text << std::move(value);
}

inline Element action(std::string label, std::function<void()> handler) {
    return Button(std::move(label)) | Variant << actionButtonVariant()
        | OnCommand << std::move(handler);
}

inline Element page(std::string title, Element content) {
    return jewel::Page() | Title << std::move(title)
        | Children << Elements{std::move(content)};
}

inline Element demoTab(std::string header, Element content) {
    return TabItem(std::move(header)) | properties::Page << std::move(content);
}

inline Element demoPage(std::string title, std::string body) {
    return jewel::Page() | Title << std::move(title)
        | Padding << Thickness::all(16.0f)
        | Children << Elements{text(std::move(body), Scale::BodyMedium)};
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

inline std::string withSnippetNamespaces(std::string code) {
    if (code.find("using namespace") != std::string::npos) {
        return code;
    }
    return "using namespace jewel;\nusing namespace jewel::properties;\n" + code;
}

inline DemoCase demoCase(std::string title,
                         std::string code,
                         Element preview,
                         std::string description = {}) {
    return DemoCase{std::move(title), std::move(description),
                    constant(withSnippetNamespaces(std::move(code))), std::move(preview)};
}

inline DemoCase liveDemo(std::string title, Binding<std::string> code, Element preview,
                         Element options, std::string description) {
    return DemoCase{std::move(title), std::move(description),
                    code.map([](const std::string& text) { return withSnippetNamespaces(text); }),
                    Column() | Spacing << 16.0f
                        | Children << Elements{std::move(preview), std::move(options)}};
}

inline Element demoSwitch(std::string label, Property<bool>& state) {
    return Row() | Spacing << 8.0f | Children << Elements{
        ToggleSwitch() | Checked << bindTwoWay(state) | Name << label,
        text(std::move(label), Scale::BodyMedium),
    };
}

inline jewel::Font codeFont() {
    return Font::fromFamilies(FontFamilyList{FontFamily::generic(GenericFamily::Monospace),
                                             FontFamily::systemUI()},
                              13.0f);
}

inline Element codeBlock(Binding<std::string> code) {
    Element copy = Button("复制代码") | Variant << subtleButtonVariant()
        | properties::HorizontalAlignment << HorizontalAlignment::Right
        | OnCommand << [code] {
            SnackbarRequest status;
            status.message = copyExampleCode(code.value()) ? "代码已复制" : "复制失败，请检查剪贴板后重试";
            Application::current().snackbarService().show(std::move(status));
        };
    Element snippet = TextBlock() | properties::TypeScale << Scale::BodySmall
        | properties::Font << codeFont() | Wrapping << TextWrapping::Wrap
        | Text << std::move(code);
    Element codeSurface = Border()
        | Background << Application::current().theme().brush(style::ColorRole::SurfaceContainerLow)
        | properties::CornerRadii << CornerRadii::uniform(8.0f)
        | Padding << Thickness::all(12.0f)
        | Children << Elements{std::move(snippet)};
    return Expander("查看 C++ 代码")
        | Content << (Column() | Spacing << 8.0f
                          | Padding << Thickness::all(12.0f)
                          | Children << Elements{std::move(copy), std::move(codeSurface)});
}

inline Element exampleLayout(const PageInfo& info, std::vector<DemoCase> examples) {
    const std::string url = githubSourceUrl(info.sourcePath);
    Element sourceLink = Button("查看页面源码  ↗")
        | Variant << subtleButtonVariant()
        | TooltipService::Text << url
        | OnCommand << [url] { openExternalUrl(url); };
    const std::string category = std::string_view(info.group) == "框架" ? "特性" : "控件";
    Element header = Card() | Variant << "filled"
        | Padding << Thickness::all(20.0f)
        | Content
            << (Column() | Spacing << 8.0f | Children << Elements{
                    text(category + "  /  " + info.group + "  ·  " +
                             std::to_string(examples.size()) + " 个示例",
                         Scale::LabelLarge),
                    Dock() | Children << Elements{
                        sourceLink | Dock::Side << DockSide::Right,
                        text(std::string(info.name), Scale::HeadlineMedium) | Dock::Side
                            << DockSide::Fill,
                    },
                    TextBlock(info.description) | Wrapping << TextWrapping::Wrap,
                });
    Elements cards;
    cards.reserve(examples.size() + 1);
    cards.push_back(std::move(header));
    for (DemoCase& example : examples) {
        Elements content{
            text(std::to_string(cards.size()) + ".  " + example.title, Scale::TitleMedium),
        };
        if (!example.description.empty()) {
            content.push_back(TextBlock(std::move(example.description))
                              | Wrapping << TextWrapping::Wrap);
        }
        content.push_back(Card() | Variant << "filled"
                          | Padding << Thickness::all(16.0f)
                          | Content << std::move(example.preview));
        content.push_back(codeBlock(std::move(example.code)));
        cards.push_back(Column() | Spacing << 10.0f
                         | Children << std::move(content));
    }

    return ScrollViewer() | HorizontalScrollBarVisibility
            << ScrollBarVisibility::Disabled
        | Content
            << (Column() | Spacing << 28.0f
                | Padding << Thickness::all(24.0f)
                | Children << std::move(cards));
}

} // namespace gallery
