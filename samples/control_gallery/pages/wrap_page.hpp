#pragma once

#include <jewel/ui/controls/chip.hpp>
#include <jewel/ui/controls/wrap.hpp>

#include "../control_page.hpp"

namespace gallery {

class WrapPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Wrap",
        .group = "布局",
        .description = "缩窄窗口，观察子元素自动换行。",
        .code = "Wrap().spacing(8.0f).lineSpacing(8.0f)",
    };

    explicit WrapPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return Wrap()
            .spacing(8.0f)
            .lineSpacing(8.0f)
            .children({Chip("设计"), Chip("开发"), Chip("测试"), Chip("发布"), Chip("维护")})
            .maxWidth(240.0f);
    }
};

} // namespace gallery
