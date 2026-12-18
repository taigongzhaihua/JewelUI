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
        .description = "比较圆点、数字、溢出文字和附加徽标。",
        .code = "Badge(\"99+\")",
    };

    explicit BadgePage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        const Element iconElement = Element(VectorImage(iconDocument()));
        const auto place = [](Element element) {
            return element.withProperty(Widget::HorizontalAlignmentKey, HorizontalAlignment::Left)
                .withProperty(Widget::VerticalAlignmentKey, VerticalAlignment::Center);
        };
        const auto badgedIcon = [&iconElement](std::string text) {
            IconButton button;
            button.content(iconElement);
            button.onClick(
                [](const RoutedEventArgs&) { log(LogLevel::Info, "badged icon clicked"); });
            return Badge::attach(Element(std::move(button)), BadgeOptions{.text = std::move(text)});
        };
        Badge small;
        Badge digit("3");
        Badge twoDigits("12");
        Badge overflow("99+");
        Badge maxOverflow("999+");
        return Element(Column()
                           .spacing(24.0f)
                           .padding(Thickness::all(24.0f))
                           .children({
                               Row().spacing(20.0f).children({
                                   place(Element(std::move(small))),
                                   place(Element(std::move(digit))),
                                   place(Element(std::move(twoDigits))),
                                   place(Element(std::move(overflow))),
                                   place(Element(std::move(maxOverflow))),
                               }),
                               Row().spacing(24.0f).children({
                                   place(badgedIcon("3")),
                                   place(badgedIcon("")),
                                   place(badgedIcon("99+")),
                               }),
                           }));
    }
};

} // namespace gallery
