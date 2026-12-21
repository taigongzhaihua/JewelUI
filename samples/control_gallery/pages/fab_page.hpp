#pragma once

#include <jewel/ui/controls/fab.hpp>
#include <jewel/ui/controls/vector_image.hpp>

#include "../control_page.hpp"
#include "../icons.hpp"

namespace gallery {

class FabPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Fab",
        .group = "按钮",
        .description = "比较浮动操作按钮的尺寸、配色、扩展与禁用状态。",
        .code = "Fab(\"新建\").variant(\"primary\")",
    };

    explicit FabPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        const SvgDocument icon = iconDocument();
        const Element iconElement = Element(VectorImage(icon));
        const auto place = [](Element element) {
            return element.withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left)
                .withProperty(Widget::VerticalAlignmentKey, VerticalAlignment::Center);
        };
        const auto logClick = [](std::string name) {
            return [name = std::move(name)](const RoutedEventArgs&) {
                log(LogLevel::Info, "fab clicked: " + name);
            };
        };
        const bool everyday = everydayDesign();
        Fab small(iconElement);
        small.size(style::FabSize::Small).variant("primary").onClick(logClick("small"));
        Fab regular(iconElement);
        regular.size(style::FabSize::Regular)
            .variant(everyday ? "normal" : "secondary")
            .onClick(logClick("regular"));
        Fab large(iconElement);
        large.size(style::FabSize::Large)
            .variant(everyday ? "primary" : "tertiary")
            .onClick(logClick("large"));
        Fab extended(iconElement, "Compose");
        extended.variant("primary").onClick(logClick("extended"));
        Fab labelOnly("Reroute");
        labelOnly.variant(everyday ? "normal" : "surface").onClick(logClick("label-only"));
        Fab disabled(iconElement, "Disabled");
        disabled.variant("primary").enabled(false);
        return Element(Column()
                           .spacing(24.0f)
                           .padding(Thickness::all(24.0f))
                           .children({
                               Row().spacing(24.0f).children({
                                   place(Element(std::move(small))),
                                   place(Element(std::move(regular))),
                                   place(Element(std::move(large))),
                               }),
                               Row().spacing(24.0f).children({
                                   place(Element(std::move(extended))),
                                   place(Element(std::move(labelOnly))),
                                   place(Element(std::move(disabled))),
                               }),
                           }));
    }
};

} // namespace gallery
