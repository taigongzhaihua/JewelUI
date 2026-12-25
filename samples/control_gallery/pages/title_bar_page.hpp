#pragma once

#include <jewel/ui/controls/title_bar.hpp>

#include "../control_page.hpp"

namespace gallery {

class TitleBarPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "TitleBar",
        .group = "导航",
        .description = "演示自定义标题栏与是否显示最大化按钮的差异。",
        .sourcePath = "samples/control_gallery/pages/title_bar_page.hpp",
    };

    explicit TitleBarPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "自定义标题栏",
                "TitleBar(\"自定义标题栏\")\n"
                "    | ShowMaximize << false\n"
                "    | MinWidth << 520.0f",
                TitleBar("自定义标题栏") | ShowMaximize << (false) | MinWidth << (520.0f),
                "用于 WindowMode::TitleBarless 窗口，支持拖动、双击与系统菜单。"),
            demoCase(
                "显示最大化按钮",
                "TitleBar(\"文档\") | MinWidth << 520.0f",
                TitleBar("文档") | MinWidth << (520.0f),
                "默认显示最大化/还原按钮。"),
        };
    }
};

} // namespace gallery
