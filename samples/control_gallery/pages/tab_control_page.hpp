#pragma once

#include <jewel/ui/controls/tab_control.hpp>

#include "../control_page.hpp"

namespace gallery {

class TabControlPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "TabControl",
        .group = "导航",
        .description = "点击标签或用左右方向键切换页面。",
        .code = "TabControl().selectedIndex(0)",
    };

    explicit TabControlPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<int> tabIndex{0};

    Computed<std::string> caption =
        computed([this] { return std::string("当前标签：" + std::to_string(tabIndex.get())); });

    Element preview() {
        return Column().spacing(16.0f).children({
            Element(TabControl().children({
                        demoTab("常规", demoPage("常规设置", "这是第一个标签页的 Page 内容。")),
                        demoTab("外观", demoPage("外观设置", "这是第二个标签页的 Page 内容。")),
                        demoTab("关于", demoPage("关于", "这是第三个标签页的 Page 内容。")),
                    }))
                .withProperty(Widget::MinHeightKey, 160.0f)
                .withBinding(TabControl::SelectedIndexKey, bindTwoWay(tabIndex)),
            text(bind(caption)),
        });
    }
};

} // namespace gallery
