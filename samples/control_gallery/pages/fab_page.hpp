#pragma once

#include <jewel/ui/controls/fab.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"
#include "../icons.hpp"

namespace gallery {

class FabPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Fab",
        .group = "按钮",
        .description = "演示浮动操作按钮的尺寸、扩展形态、外观与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/fab_page.hpp",
    };

    explicit FabPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Element placed(Element element) {
        return element | properties::HorizontalAlignment << HorizontalAlignment::Left
            | properties::VerticalAlignment << VerticalAlignment::Center;
    }

    Element makeFab(style::FabSize size, const char* variant, bool extended, bool enabled) {
        const Element iconElement = Element(VectorImage(iconDocument()));
        Fab fab = extended ? Fab(iconElement, "新建") : Fab(iconElement);
        fab.size(size).variant(variant).onClick([](const RoutedEventArgs&) {
            log(LogLevel::Info, "fab clicked");
        });
        if (!enabled) {
            fab.enabled(false);
        }
        return placed(Element(std::move(fab)));
    }

    std::vector<DemoCase> examples() {
        const bool everyday = everydayDesign();
        const char* regularVariant = everyday ? "normal" : "secondary";
        const char* largeVariant = everyday ? "primary" : "tertiary";
        const char* labelVariant = everyday ? "normal" : "surface";
        const std::string sizeCode =
            std::string("Fab(icon).size(style::FabSize::Small).variant(\"primary\")\n"
                        "Fab(icon).size(style::FabSize::Regular).variant(\"") +
            regularVariant + "\")\nFab(icon).size(style::FabSize::Large).variant(\"" +
            largeVariant + "\")";
        const std::string extendedCode =
            std::string("Fab(icon, \"新建\").variant(\"primary\")\n"
                        "Fab(\"新建\").variant(\"") +
            labelVariant + "\")";
        return {
            demoCase("尺寸", sizeCode,
                     Row().spacing(24.0f).children({
                         makeFab(style::FabSize::Small, "primary", false, true),
                         makeFab(style::FabSize::Regular, regularVariant, false, true),
                         makeFab(style::FabSize::Large, largeVariant, false, true),
                     }),
                     "同一图标按钮支持 Small / Regular / Large 三种尺寸。"),
            demoCase("扩展与纯文字", extendedCode,
                     Row().spacing(24.0f).children({
                         makeFab(style::FabSize::Regular, "primary", true, true),
                         placed(Element(Fab("新建").variant(labelVariant))),
                     }),
                     "扩展 FAB 同时显示图标与标签，也可以只显示文字。"),
            demoCase("禁用状态",
                     "Element(Fab(icon, \"新建\").variant(\"primary\").enabled(false))",
                     Row().spacing(24.0f).children({
                         makeFab(style::FabSize::Regular, "primary", true, false),
                     }),
                     "禁用后不响应点击。"),
        };
    }
};

} // namespace gallery
