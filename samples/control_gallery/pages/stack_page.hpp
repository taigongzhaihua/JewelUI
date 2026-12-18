#pragma once

#include <jewel/ui/controls/stack.hpp>

#include "../control_page.hpp"

namespace gallery {

class StackPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Stack",
        .group = "布局",
        .description = "将多个子元素叠放在同一位置。",
        .code = "Stack().children({Card(), TextBlock(\"前景\")})",
    };

    explicit StackPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return Stack().children(
            {Card().minWidth(240.0f).minHeight(96.0f), text("前景文字", Scale::TitleMedium)});
    }
};

} // namespace gallery
