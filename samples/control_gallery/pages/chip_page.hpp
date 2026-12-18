#pragma once

#include <jewel/ui/controls/chip.hpp>

#include "../control_page.hpp"

namespace gallery {

class ChipPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Chip",
        .group = "按钮",
        .description = "比较辅助芯片与可选中的筛选芯片。",
        .code = "Chip(\"筛选\").variant(\"filter\")",
    };

    explicit ChipPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return Row().spacing(12.0f).children({
            Element(Chip("辅助芯片"))
                .withProperty(Widget::TooltipKey,
                              std::string("工具提示：指针停在这里 0.6 秒就弹出来，"
                                          "它是一块浮层窗口，移开就收起")),
            Element(Chip("筛选"))
                .withProperty(Chip::VariantKey, std::string("filter"))
                .withProperty(Chip::IsCheckedKey, false)
                .withProperty(Widget::TooltipKey, std::string("筛选：可选中")),
            Element(Chip("已筛选"))
                .withProperty(Chip::VariantKey, std::string("filter"))
                .withProperty(Chip::IsCheckedKey, true)
                .withProperty(Widget::TooltipKey,
                              std::string("提示条贴着控件下沿；下面放不下时会翻到上面")),
        });
    }
};

} // namespace gallery
