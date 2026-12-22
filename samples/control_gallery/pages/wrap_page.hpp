#pragma once

#include <jewel/ui/controls/chip.hpp>
#include <jewel/ui/controls/wrap.hpp>

#include "../control_page.hpp"

namespace gallery {

class WrapPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Wrap",
        .group = "布局",
        .description = "演示不同可用宽度下的自动换行。",
        .sourcePath = "samples/control_gallery/pages/wrap_page.hpp",
    };

    explicit WrapPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    static Element chips(float maxWidth) {
        return Wrap()
            .spacing(8.0f)
            .lineSpacing(8.0f)
            .children({Chip("设计"), Chip("开发"), Chip("测试"), Chip("发布"), Chip("维护")})
            .maxWidth(maxWidth);
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "窄容器换行",
                "Wrap()\n"
                "    .spacing(8.0f)\n"
                "    .lineSpacing(8.0f)\n"
                "    .children({Chip(\"设计\"), Chip(\"开发\"), ...})\n"
                "    .maxWidth(240.0f)",
                chips(240.0f),
                "空间不足时自动折到下一行，行距由 lineSpacing 控制。"),
            demoCase(
                "宽容器排列",
                "Wrap()\n"
                "    .spacing(8.0f)\n"
                "    .lineSpacing(8.0f)\n"
                "    .children({Chip(\"设计\"), Chip(\"开发\"), ...})\n"
                "    .maxWidth(420.0f)",
                chips(420.0f),
                "可用宽度增大后，更多子元素留在同一行。"),
        };
    }
};

} // namespace gallery
