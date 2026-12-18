#pragma once

#include <jewel/ui/controls/scroll_content_presenter.hpp>

#include "../control_page.hpp"

namespace gallery {

class ScrollContentPresenterPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ScrollContentPresenter",
        .group = "滚动",
        .description = "滚动内容呈现器将超出视口的内容裁剪。",
        .code = "ScrollContentPresenter().verticalScrollable(true)",
    };

    explicit ScrollContentPresenterPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        ScrollContentPresenter presenter;
        presenter.verticalScrollable(true);
        presenter.content(Column().spacing(12.0f).children({
            Button("第一行"),
            Button("第二行"),
            Button("第三行"),
        }));
        return presenter.maxHeight(90.0f);
    }
};

} // namespace gallery
