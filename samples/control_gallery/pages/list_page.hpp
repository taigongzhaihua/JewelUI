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
        .description = "点击列表行，或用方向键移动选择。",
        .code = "List().selectedIndex(0)",
    };

    explicit ListPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        const SvgDocument icon = iconDocument();
        return List()
            .source(rowsSource({
                Element(ListItem("收件箱").trailingText("24")).withKey("inbox"),
                Element(ListItem("已加星标").supportingText("共 3 项")).withKey("starred"),
                Element(ListItem("离线相册")
                            .supportingText("点一下选中这一行")
                            .content(Element(VectorImage(icon))))
                    .withKey("album"),
            }))
            .selectedIndex(0);
    }
};

} // namespace gallery
