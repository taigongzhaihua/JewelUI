#pragma once

#include <jewel/ui/controls/badge.hpp>
#include <jewel/ui/controls/icon_button.hpp>
#include <jewel/ui/controls/vector_image.hpp>
#include <jewel/ui/properties.hpp>

#include <cstdint>
#include <optional>
#include <utility>

#include "../control_page.hpp"
#include "../icons.hpp"

namespace gallery {

class BadgePage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Badge",
        .group = "反馈",
        .description = "演示独立徽标、通过附加属性附着到控件，以及选择不同锚点方位。",
        .sourcePath = "samples/control_gallery/pages/badge_page.hpp",
    };

    explicit BadgePage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Element place(Element element) {
        return element | properties::HorizontalAlignment << HorizontalAlignment::Left
            | properties::VerticalAlignment << VerticalAlignment::Center;
    }

    Element badgedIcon(std::string label, std::optional<BadgeAnchor> anchor = std::nullopt) {
        Element element = IconButton(Element(VectorImage(iconDocument())))
            | OnClick << [](const RoutedEventArgs&) {
                  log(LogLevel::Info, "badged icon clicked");
              }
            | Badge::AttachedText << std::move(label);
        if (anchor.has_value()) {
            element = element | Badge::Anchor << *anchor;
        }
        return element;
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "独立徽标",
                "jewel::Badge()\n"
                "jewel::Badge(\"3\")\n"
                "jewel::Badge(\"12\")\n"
                "jewel::Badge(\"99+\")\n"
                "jewel::Badge(\"999+\")",
                Row() | Spacing << 20.0f | Children << Elements{
                    place(jewel::Badge()),
                    place(jewel::Badge("3")),
                    place(jewel::Badge("12")),
                    place(jewel::Badge("99+")),
                    place(jewel::Badge("999+")),
                },
                "空文本绘制 6×6 圆点，非空文本绘制计数徽标。"),
            demoCase(
                "附着到右上角（默认）",
                "Row() | Spacing << 32.0f | Children << Elements{\n"
                "    Element(iconButton)\n"
                "        | Badge::AttachedText << std::string(\"3\"),\n"
                "    Element(iconButton)\n"
                "        | Badge::AttachedText << std::string{},\n"
                "    Element(iconButton)\n"
                "        | Badge::AttachedText << std::string(\"99+\"),\n"
                "}",
                Row() | Spacing << (32.0f) | Children << Elements{
                    place(badgedIcon("3")),
                    place(badgedIcon("")),
                    place(badgedIcon("99+")),
                },
                "徽标中心对准控件右上角，部分徽标本体伸出控件边界。"),
            demoCase(
                "选择附着方位",
                "auto badged = [](IconButton button, std::string text,\n"
                "                 BadgeAnchor anchor) {\n"
                "    return std::move(button)\n"
                "        | Badge::AttachedText << std::move(text)\n"
                "        | Badge::Anchor << anchor;\n"
                "};\n"
                "Row() | Spacing << 48.0f | Children << Elements{\n"
                "    badged(iconButton, \"3\", BadgeAnchor::TopLeft),\n"
                "    badged(iconButton, \"3\", BadgeAnchor::Top),\n"
                "    badged(iconButton, \"3\", BadgeAnchor::Center),\n"
                "    badged(iconButton, \"99+\", BadgeAnchor::BottomLeft),\n"
                "    badged(iconButton, \"3\", BadgeAnchor::BottomRight),\n"
                "}",
                Row() | Spacing << (48.0f) | Children << Elements{
                    place(badgedIcon("3", BadgeAnchor::TopLeft)),
                    place(badgedIcon("3", BadgeAnchor::Top)),
                    place(badgedIcon("3", BadgeAnchor::Center)),
                    place(badgedIcon("99+", BadgeAnchor::BottomLeft)),
                    place(badgedIcon("3", BadgeAnchor::BottomRight)),
                },
                "BadgeAnchor 可选九个方位；徽标中心始终落在所选锚点上，可用偏移属性继续微调。"),
        };
    }
};

} // namespace gallery
