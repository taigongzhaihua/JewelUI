#pragma once

#include <jewel/ui/controls/tab_item.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class TabItemPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "TabItem",
        .group = "导航",
        .description = "比较选中、禁用和普通标签头。",
        .sourcePath = "samples/control_gallery/pages/tab_item_page.hpp",
    };

    explicit TabItemPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, {demoCase(
            "禁用标签", "demoTab(\"不可用\", demoPage(\"不可用\", \"禁用项\"))\n"
                        "    | as<TabItem> | Enabled << false", preview())}));
    }

private:
    Element preview() {
        return TabControl()
            | Children << Elements{
                demoTab("概览", demoPage("概览", "标签头与对应页面由同一个 TabItem 提供。")),
                demoTab("不可用", demoPage("不可用", "禁用项"))
                    | as<TabItem> | Enabled << false,
                demoTab("详情", demoPage("详情", "方向键会跳过禁用的标签。")),
            }
            | MinHeight << (160.0f);
    }
};

} // namespace gallery
