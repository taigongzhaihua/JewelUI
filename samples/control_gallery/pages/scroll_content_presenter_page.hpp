#pragma once

#include <jewel/ui/controls/scroll_content_presenter.hpp>

#include "../control_page.hpp"

namespace gallery {

class ScrollContentPresenterPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "ScrollContentPresenter",
        .group = "滚动",
        .description = "滚动内容呈现器将超出视口的内容裁剪。",
        .code = "ScrollContentPresenter() | VerticalScrollable << true",
    };

    explicit ScrollContentPresenterPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return ScrollContentPresenter() | VerticalScrollable << true
            | Content
                << (Column() | Spacing << 12.0f | Children << Elements{
                        Button("第一行"),
                        Button("第二行"),
                        Button("第三行"),
                    })
            | MaxHeight << 90.0f;
    }
};

} // namespace gallery
