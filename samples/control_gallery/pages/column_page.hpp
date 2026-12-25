#pragma once

#include <jewel/ui/controls/stack.hpp>

#include "../control_page.hpp"

namespace gallery {

class ColumnPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Column",
        .group = "布局",
        .description = "演示纵向排列与分组内容。",
        .sourcePath = "samples/control_gallery/pages/column_page.hpp",
    };

    explicit ColumnPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "基础纵向排列",
                "Column() | Spacing << 12.0f\n"
                "    | Children << Elements{Button(\"上\"), Button(\"下\")}",
                Column() | Spacing << (12.0f) | Children << Elements{Button("上"), Button("下")},
                "子元素保持自身高度，沿垂直方向依次排列。"),
            demoCase(
                "分组内容",
                "Column() | Spacing << 8.0f\n"
                "    | Children << Elements{\n"
                "          TextBlock(\"通知\"),\n"
                "          TextBlock(\"开启后显示提醒\"),\n"
                "          Button(\"保存\"),\n"
                "      }",
                Column() | Spacing << (8.0f) | Children << Elements{
                    text("通知", Scale::TitleMedium),
                    text("开启后显示提醒", Scale::BodyMedium),
                    Button("保存"),
                },
                "按标题、说明、操作的顺序纵向组织内容。"),
        };
    }
};

} // namespace gallery
