#pragma once

#include <jewel/ui/controls/progress_bar.hpp>

#include "../control_page.hpp"

namespace gallery {

class ProgressBarPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ProgressBar",
        .group = "反馈",
        .description = "对比固定进度与不定进度条。",
        .code = "ProgressBar().value(35.0f)",
    };

    explicit ProgressBarPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return Column().spacing(12.0f).children({
            Element(ProgressBar()).withProperty(ProgressBar::ValueKey, 35.0f),
            Element(ProgressBar()).withProperty(ProgressBar::IsIndeterminateKey, true),
        });
    }
};

} // namespace gallery
