#pragma once

#include <jewel/ui/controls/badge.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/vector_image.hpp>

#include <cstdint>
#include <optional>
#include <utility>

#include "../control_page.hpp"
#include "../icons.hpp"

namespace gallery {

class BadgePage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Badge",
        .group = "反馈",
        .description = "演示独立徽标、通过附加属性附着到控件，以及选择不同锚点方位。",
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

    Element badgedIcon(std::string label, std::optional<BadgeAnchor> anchor = std::nullopt) {
        IconButton button;
        button.content(Element(VectorImage(iconDocument())));
        button.onClick(
            [](const RoutedEventArgs&) { log(LogLevel::Info, "badged icon clicked"); });
        Element element = Element(std::move(button))
                              .withAttached(Badge::textProperty(),
                                            AttachedValue(std::move(label)));
        if (anchor.has_value()) {
            element = element.withAttached(
                Badge::anchorProperty(),
                AttachedValue(static_cast<std::int64_t>(*anchor)));
        }
        return element;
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
                "附着到右上角（默认）",
                "Row().spacing(32.0f).children({\n"
                "    Element(iconButton)\n"
                "        .withAttached(Badge::textProperty(),\n"
                "                      AttachedValue(std::string(\"3\"))),\n"
                "    Element(iconButton)\n"
                "        .withAttached(Badge::textProperty(),\n"
                "                      AttachedValue(std::string{})),\n"
                "    Element(iconButton)\n"
                "        .withAttached(Badge::textProperty(),\n"
                "                      AttachedValue(std::string(\"99+\"))),\n"
                "})",
                Row().spacing(32.0f).children({
                    place(badgedIcon("3")),
                    place(badgedIcon("")),
                    place(badgedIcon("99+")),
                }),
                "徽标中心对准控件右上角，部分徽标本体伸出控件边界。"),
            demoCase(
                "选择附着方位",
                "auto badged = [](IconButton button, std::string text,\n"
                "                 BadgeAnchor anchor) {\n"
                "    return Element(std::move(button))\n"
                "        .withAttached(Badge::textProperty(),\n"
                "                      AttachedValue(std::move(text)))\n"
                "        .withAttached(Badge::anchorProperty(),\n"
                "                      AttachedValue(\n"
                "                          static_cast<std::int64_t>(anchor)));\n"
                "};\n"
                "Row().spacing(48.0f).children({\n"
                "    badged(iconButton, \"3\", BadgeAnchor::TopLeft),\n"
                "    badged(iconButton, \"3\", BadgeAnchor::Top),\n"
                "    badged(iconButton, \"3\", BadgeAnchor::Center),\n"
                "    badged(iconButton, \"99+\", BadgeAnchor::BottomLeft),\n"
                "    badged(iconButton, \"3\", BadgeAnchor::BottomRight),\n"
                "})",
                Row().spacing(48.0f).children({
                    place(badgedIcon("3", BadgeAnchor::TopLeft)),
                    place(badgedIcon("3", BadgeAnchor::Top)),
                    place(badgedIcon("3", BadgeAnchor::Center)),
                    place(badgedIcon("99+", BadgeAnchor::BottomLeft)),
                    place(badgedIcon("3", BadgeAnchor::BottomRight)),
                }),
                "BadgeAnchor 可选九个方位；徽标中心始终落在所选锚点上，可用偏移属性继续微调。"),
        };
    }
};

} // namespace gallery
