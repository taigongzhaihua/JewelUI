#pragma once

#include <jewel/ui/controls/badge.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/vector_image.hpp>

#include "../control_page.hpp"
#include "../icons.hpp"

namespace gallery {

class BadgePage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Badge",
        .group = "反馈",
        .description = "演示独立徽标的点、数字、溢出文字以及附着到控件上的徽标。",
        .sourcePath = "samples/control_gallery/pages/badge_page.hpp",
    };

    explicit BadgePage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Element place(Element element) {
        return element.withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left)
            .withProperty(Widget::VerticalAlignmentKey, VerticalAlignment::Center);
    }

    Element badgedIcon(std::string label) {
        const Element iconElement = Element(VectorImage(iconDocument()));
        IconButton button;
        button.content(iconElement);
        button.onClick(
            [](const RoutedEventArgs&) { log(LogLevel::Info, "badged icon clicked"); });
        return Badge::attach(Element(std::move(button)), BadgeOptions{.text = std::move(label)});
    }

    std::vector<DemoCase> examples() {
        Badge small;
        Badge digit("3");
        Badge twoDigits("12");
        Badge overflow("99+");
        Badge maxOverflow("999+");
        return {
            demoCase(
                "独立徽标",
                "Badge()\n"
                "Badge(\"3\")\n"
                "Badge(\"12\")\n"
                "Badge(\"99+\")\n"
                "Badge(\"999+\")",
                Row().spacing(20.0f).children({
                    place(Element(std::move(small))),
                    place(Element(std::move(digit))),
                    place(Element(std::move(twoDigits))),
                    place(Element(std::move(overflow))),
                    place(Element(std::move(maxOverflow))),
                }),
                "空文本绘制 6×6 圆点，非空文本绘制计数徽标。"),
            demoCase(
                "附着到控件",
                "Badge::attach(\n"
                "    Element(std::move(iconButton)),\n"
                "    BadgeOptions{.text = \"3\"})",
                Row().spacing(24.0f).children({
                    place(badgedIcon("3")),
                    place(badgedIcon("")),
                    place(badgedIcon("99+")),
                }),
                "徽标贴在控件右上角，可超出控件边界。"),
        };
    }
};

} // namespace gallery
