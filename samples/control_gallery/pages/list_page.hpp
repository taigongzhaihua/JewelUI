#pragma once

#include <jewel/ui/controls/list.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/vector_image.hpp>

#include "../control_page.hpp"
#include "../icons.hpp"

namespace gallery {

class ListPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "List",
        .group = "集合",
        .description = "演示列表行选择、丰富行内容以及方向键漫游。",
        .sourcePath = "samples/control_gallery/pages/list_page.hpp",
    };

    explicit ListPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    std::vector<DemoCase> examples() {
        const SvgDocument icon = iconDocument();
        return {
            demoCase(
                "单选列表",
                "List()\n"
                "    .source(rowsSource({\n"
                "        Element(ListItem(\"收件箱\").trailingText(\"24\")).withKey(\"inbox\"),\n"
                "        Element(ListItem(\"已加星标\").supportingText(\"共 3 项\")).withKey(\"starred\"),\n"
                "        Element(ListItem(\"草稿\").trailingText(\"2\")).withKey(\"drafts\"),\n"
                "    }))\n"
                "    .selectedIndex(0)",
                Element(List()
                             .source(rowsSource({
                                 Element(ListItem("收件箱").trailingText("24")).withKey("inbox"),
                                 Element(ListItem("已加星标").supportingText("共 3 项"))
                                     .withKey("starred"),
                                 Element(ListItem("草稿").trailingText("2")).withKey("drafts"),
                             }))
                             .selectedIndex(0)
                             .onActivated([](std::size_t index) {
                                 log(LogLevel::Info,
                                     "list activated: " + std::to_string(index));
                             }))
                    .withProperty(Widget::MinWidthProperty, 360.0f)
                    .withProperty(Widget::MaxWidthProperty, 360.0f)
                    .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Left),
                "点击一行或用方向键移动焦点，选中状态由 List 统一维护。"),
            demoCase(
                "带头像与辅助文字的行",
                "Element(ListItem(\"相册\"))\n"
                "    .supportingText(\"共 24 项\")\n"
                "    .content(Element(VectorImage(icon)))",
                Element(List()
                             .source(rowsSource({
                                 Element(ListItem("相册")
                                             .supportingText("共 24 项")
                                             .content(Element(VectorImage(icon))))
                                     .withKey("album"),
                                 Element(ListItem("离线文件")
                                             .supportingText("不可编辑")
                                             .enabled(false))
                                     .withKey("offline"),
                                 Element(ListItem("共享给我").trailingText("刚刚"))
                                     .withKey("shared"),
                             }))
                             .selectedIndex(0)
                             .onActivated([](std::size_t index) {
                                 log(LogLevel::Info,
                                     "list activated: " + std::to_string(index));
                             }))
                    .withProperty(Widget::MinWidthProperty, 360.0f)
                    .withProperty(Widget::MaxWidthProperty, 360.0f)
                    .withProperty(Widget::HorizontalAlignmentProperty, HorizontalAlignment::Left),
                "行内容可以自由组合图标、辅助文本和尾部文本。"),
        };
    }
};

} // namespace gallery
