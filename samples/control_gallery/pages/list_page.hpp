#pragma once

#include <jewel/ui/controls/list.hpp>
#include <jewel/ui/controls/list_item.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"
#include "../icons.hpp"

namespace gallery {

class ListPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "List",
        .group = "集合",
        .description = "演示列表行选择、丰富行内容以及方向键漫游。",
        .sourcePath = "samples/control_gallery/pages/list_page.hpp",
    };

    explicit ListPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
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
                "    | properties::Source << rowsSource({\n"
                "          Element(ListItem(\"收件箱\") | TrailingText << \"24\")\n"
                "              | Key << \"inbox\",\n"
                "          Element(ListItem(\"已加星标\") | SupportingText << \"共 3 项\")\n"
                "              | Key << \"starred\",\n"
                "          Element(ListItem(\"草稿\") | TrailingText << \"2\")\n"
                "              | Key << \"drafts\",\n"
                "      })\n"
                "    | SelectedIndex << 0",
                Element(List()
                             | properties::Source << (rowsSource({
                                 Element(ListItem("收件箱") | TrailingText << ("24")) | Key << "inbox",
                                 Element(ListItem("已加星标") | SupportingText << ("共 3 项"))
                                     | Key << "starred",
                                 Element(ListItem("草稿") | TrailingText << ("2")) | Key << "drafts",
                             }))
                             | SelectedIndex << (0)
                             | OnActivated << ([](std::size_t index) {
                                 log(LogLevel::Info,
                                     "list activated: " + std::to_string(index));
                             }))
                    | MinWidth << 360.0f
                    | MaxWidth << 360.0f
                    | properties::HorizontalAlignment << HorizontalAlignment::Left,
                "点击一行或用方向键移动焦点，选中状态由 List 统一维护。"),
            demoCase(
                "带头像与辅助文字的行",
                "ListItem(\"相册\") | SupportingText << \"共 24 项\"\n"
                "    | Content << Element(VectorImage(icon))",
                Element(List()
                             | properties::Source << (rowsSource({
                                 Element(ListItem("相册")
                                             | SupportingText << ("共 24 项")
                                             | Content << (Element(VectorImage(icon))))
                                     | Key << "album",
                                 Element(ListItem("离线文件")
                                             | SupportingText << ("不可编辑")
                                             | Enabled << (false))
                                     | Key << "offline",
                                 Element(ListItem("共享给我") | TrailingText << ("刚刚"))
                                     | Key << "shared",
                             }))
                             | SelectedIndex << (0)
                             | OnActivated << ([](std::size_t index) {
                                 log(LogLevel::Info,
                                     "list activated: " + std::to_string(index));
                             }))
                    | MinWidth << 360.0f
                    | MaxWidth << 360.0f
                    | properties::HorizontalAlignment << HorizontalAlignment::Left,
                "行内容可以自由组合图标、辅助文本和尾部文本。"),
        };
    }
};

} // namespace gallery
