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
    return text(std::string{}, scale).withBinding(TextBlock::TextKey, std::move(value));
}

inline Element action(std::string label, std::function<void()> handler) {
    return Element(Button(std::move(label)).variant(actionButtonVariant()))
        .withCommand(Command(std::move(handler)));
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
    const char* code;
};

inline Element exampleLayout(const PageInfo& info, Element preview) {
    const auto tab = [](const char* label, Element content) {
        Element body = Column().padding(Thickness::all(24.0f)).children({std::move(content)});
        ScrollViewer scroll;
        scroll.horizontalScrollBarVisibility(ScrollBarVisibility::Auto).content(std::move(body));
        return demoTab(label, page(label, scroll));
    };
    Element header = Column()
                         .spacing(8.0f)
                         .padding(Thickness::all(24.0f))
                         .children({
                             text(std::string("控件  /  ") + info.group, Scale::BodySmall),
                             text(std::string(info.name), Scale::HeadlineMedium),
                             text(info.description, Scale::BodyMedium),
                         });
    Element tabs = TabControl().children({
        tab("交互示例", Card().variant("outlined").content(std::move(preview))),
        tab("C++ 用法", Card().variant("filled").content(text(info.code, Scale::BodyLarge))),
    });
    return Dock().children({
        Dock::dock(std::move(header), DockSide::Top),
        Dock::dock(std::move(tabs), DockSide::Fill),
    });
}

} // namespace gallery
