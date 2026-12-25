#pragma once

#include <jewel/ui/controls/chip.hpp>
#include <jewel/ui/properties.hpp>
#include <jewel/ui/tooltip_service.hpp>

#include "../control_page.hpp"

namespace gallery {

class ChipPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Chip",
        .group = "按钮",
        .description = "用紧凑标签表达可叠加的筛选条件，或在内容旁提供一个快捷操作。",
        .sourcePath = "samples/control_gallery/pages/chip_page.hpp",
    };

    explicit ChipPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, {filter(), reset()}));
    }

private:
    Property<bool> unread{false};
    Property<bool> starred{false};
    Property<bool> editable{true};
    Computed<std::string> results = computed([this] {
        const bool onlyUnread = unread.get();
        const bool onlyStarred = starred.get();
        return std::string("显示邮件：") + (onlyUnread ? (onlyStarred ? "未读且已加星" : "全部未读")
                                                     : (onlyStarred ? "全部已加星" : "全部"));
    });

    DemoCase filter() {
        auto code = bind(editable).map([](bool enabled) {
            const std::string value = enabled ? "true" : "false";
            return "using namespace jewel;\nusing namespace jewel::properties;\n"
                   "Elements filters{\n"
                   "    Chip(\"未读\") | Variant << \"filter\"\n"
                   "        | IsChecked << bindTwoWay(unread)\n"
                   "        | Enabled << " + value + ",\n"
                   "    Chip(\"已加星\") | Variant << \"filter\"\n"
                   "        | IsChecked << bindTwoWay(starred)\n"
                   "        | Enabled << " + value + ",\n};";
        });
        return liveDemo("组合两个邮件筛选条件", std::move(code),
            Column() | Spacing << (12.0f) | Children << Elements{
                Row() | Spacing << (12.0f) | Children << Elements{
                    Chip("未读") | Variant << "filter"
                        | IsChecked << bindTwoWay(unread) | Enabled << bind(editable),
                    Chip("已加星") | Variant << "filter"
                        | IsChecked << bindTwoWay(starred) | Enabled << bind(editable),
                },
                text(bind(results)),
            },
            demoSwitch("允许修改筛选条件", editable),
            "依次选中未读和已加星，再取消其中一个。filter 让每个标签独立切换，"
            "两个 Property<bool> 分别保存条件。关闭开关可暂时禁用筛选标签。");
    }

    DemoCase reset() {
        return demoCase("用辅助标签清除上面的筛选",
            "using namespace jewel;\nusing namespace jewel::properties;\n"
            "Element clear = Chip(\"清除筛选\") | TooltipService::Text << \"显示全部邮件\"\n"
            "    | OnCommand << [this] {\n"
            "        unread.set(false);\n"
            "        starred.set(false);\n"
            "    };",
            Row() | Spacing << (16.0f) | Children << Elements{
                Chip("清除筛选") | TooltipService::Text << "显示全部邮件"
                    | OnCommand << [this] {
                        unread.set(false);
                        starred.set(false);
                    },
                text(bind(results)),
            },
            "默认的 Chip 只执行命令，不保留选中状态。点击后两个示例都会显示全部邮件。");
    }
};

} // namespace gallery
