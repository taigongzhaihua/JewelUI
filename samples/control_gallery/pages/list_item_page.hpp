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
        .description = "比较带图标、辅助文字、尾部文字和禁用状态的行。",
        .code = "ListItem(\"收件箱\").trailingText(\"24\")",
    };

    explicit ListItemPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        const SvgDocument icon = iconDocument();

        const auto listItemWithIcon = [&icon](std::string title, std::string supporting) {
            ListItem item(std::move(title));
            item.supportingText(std::move(supporting));
            item.content(Element(VectorImage(icon)));
            return Element(std::move(item));
        };
        return Column().spacing(16.0f).children({
            listItemWithIcon("相册", "前置图标与辅助文字"),
            ListItem("收件箱").trailingText("24").selected(true),
            ListItem("离线文件").enabled(false),
        });
    }
};

} // namespace gallery
