#pragma once

#include <jewel/ui/controls/tab_item.hpp>

#include "../control_page.hpp"

namespace gallery {

class TabItemPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "TabItem",
        .group = "导航",
        .description = "比较选中、禁用和普通标签头。",
        .code = "TabItem(\"详情\").page(Element(Page()))",
    };

    explicit TabItemPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return TabControl()
            .children({
                demoTab("概览", demoPage("概览", "标签头与对应页面由同一个 TabItem 提供。")),
                demoTab("不可用", demoPage("不可用", "禁用项"))
                    .withProperty(Control::EnabledProperty, false),
                demoTab("详情", demoPage("详情", "方向键会跳过禁用的标签。")),
            })
            .minHeight(160.0f);
    }
};

} // namespace gallery
