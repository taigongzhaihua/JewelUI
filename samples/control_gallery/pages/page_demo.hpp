#pragma once

#include <jewel/ui/controls/page.hpp>

#include "../control_page.hpp"

namespace gallery {

class PageDemo final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Page",
        .group = "导航",
        .description = "演示页面的标题、内边距与多块内容承载。",
        .sourcePath = "samples/control_gallery/pages/page_demo.hpp",
    };

    explicit PageDemo(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "标题与内边距",
                "Page()\n"
                "    .title(\"详情\")\n"
                "    .padding(Thickness::all(16.0f))\n"
                "    .children({TextBlock(\"页面正文\")})",
                demoPage("详情", "这是一个带有 16 DIP 内边距的独立 Page。"),
                "Page 是 Frame 与 TabControl 共用的页面内容容器。"),
            demoCase(
                "多块内容",
                "Page()\n"
                "    .title(\"设置\")\n"
                "    .children({Column().spacing(12.0f).children({\n"
                "        TextBlock(\"账户\"),\n"
                "        TextBlock(\"通知\"),\n"
                "    })})",
                Page().title("设置").padding(Thickness::all(16.0f)).children({
                    Column().spacing(8.0f).children({
                        text("账户", Scale::TitleMedium),
                        text("通知", Scale::BodyMedium),
                    }),
                }),
                "页面内容可以是任意布局与控件树。"),
        };
    }
};

} // namespace gallery
