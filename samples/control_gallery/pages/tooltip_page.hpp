#pragma once

#include <jewel/ui/controls/tooltip.hpp>
#include <jewel/ui/tooltip_service.hpp>

#include "../control_page.hpp"

namespace gallery {

class TooltipPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Tooltip",
        .group = "浮层",
        .description = "鼠标悬停或通过 Tab 聚焦以显示提示。",
        .code = "Button(\"保存\").tooltip(\"保存文件\")",
    };

    explicit TooltipPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return Element(Column()
                           .padding(Thickness::all(24.0f))
                           .children({
                               TooltipService::attach(
                                   Element(Button("悬停查看提示")),
                                   TooltipOptions{.text = "保存文件（悬停触发）",
                                                  .placement = PopupPlacement::Above,
                                                  .trigger = TooltipTrigger::Hover,
                                                  .showDelay = std::chrono::milliseconds(400)}),
                               TooltipService::attach(
                                   Element(Button("聚焦查看提示")),
                                   TooltipOptions{.text = "键盘焦点提示（2 秒后自动收起）",
                                                  .placement = PopupPlacement::Right,
                                                  .trigger = TooltipTrigger::HoverOrFocus,
                                                  .showDelay = std::chrono::milliseconds(200),
                                                  .duration = std::chrono::milliseconds(2000)}),
                           }));
    }
};

} // namespace gallery
