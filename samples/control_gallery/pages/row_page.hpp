#pragma once

#include <jewel/ui/controls/stack.hpp>

#include "../control_page.hpp"

namespace gallery {

class RowPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Row",
        .group = "布局",
        .description = "演示水平排列、间距与图文混排。",
        .sourcePath = "samples/control_gallery/pages/row_page.hpp",
    };

    explicit RowPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "基础横向排列",
                "Row().spacing(12.0f).children({Button(\"左\"), Button(\"右\")})",
                Row().spacing(12.0f).children({Button("左"), Button("右")}),
                "子元素保持自身宽度，沿水平方向依次排列。"),
            demoCase(
                "图文混排",
                "Row().spacing(12.0f).children({\n"
                "    TextBlock(\"显示名称\"),\n"
                "    Button(\"修改\"),\n"
                "})",
                Row().spacing(12.0f).children({
                    text("显示名称", Scale::BodyMedium),
                    Button("修改"),
                }),
                "文本与交互控件放在同一行，按声明顺序排列。"),
        };
    }
};

} // namespace gallery
