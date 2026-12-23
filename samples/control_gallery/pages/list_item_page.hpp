#pragma once

#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/vector_image.hpp>

#include "../control_page.hpp"
#include "../icons.hpp"

namespace gallery {

class ListItemPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ListItem",
        .group = "集合",
        .description = "演示列表行的图标、辅助文字、尾部文字、选中与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/list_item_page.hpp",
    };

    explicit ListItemPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Element row(Element element) {
        return element.withProperty(Widget::MinWidthProperty, 360.0f)
            .withProperty(Widget::MaxWidthProperty, 360.0f)
            .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Left);
    }

    std::vector<DemoCase> examples() {
        const SvgDocument icon = iconDocument();
        ListItem iconRow("相册");
        iconRow.supportingText("前置图标与辅助文字");
        iconRow.content(Element(VectorImage(icon)));
        return {
            demoCase(
                "图标与辅助文字",
                "ListItem(\"相册\")\n"
                "    .supportingText(\"前置图标与辅助文字\")\n"
                "    .content(Element(VectorImage(icon)))",
                row(Element(std::move(iconRow))),
                "行首内容槽可放图标或头像，辅助文字显示在标题下方。"),
            demoCase(
                "尾部文字与选中态",
                "ListItem(\"收件箱\").trailingText(\"24\").selected(true)",
                row(Element(ListItem("收件箱").trailingText("24").selected(true))),
                "尾部文字右对齐，选中状态由列表注入或直接指定。"),
            demoCase(
                "禁用状态",
                "Element(ListItem(\"离线文件\").enabled(false))",
                row(Element(ListItem("离线文件").enabled(false))),
                "禁用行不响应点击与键盘激活。"),
        };
    }
};

} // namespace gallery
