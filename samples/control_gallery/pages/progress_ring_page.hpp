#pragma once

#include <jewel/ui/controls/progress_ring.hpp>

#include "../control_page.hpp"

namespace gallery {

class ProgressRingPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "ProgressRing",
        .group = "反馈",
        .description = "比较固定进度与循环圆环。",
        .code = "ProgressRing().value(70.0f)",
    };

    explicit ProgressRingPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Element preview() {
        return Row().spacing(16.0f).children({
            Element(ProgressRing()).withProperty(ProgressRing::ValueKey, 70.0f),
            Element(ProgressRing()).withProperty(ProgressRing::IsIndeterminateKey, true),
            text("圆环：确定态 / 不定态", Scale::BodyMedium),
        });
    }
};

} // namespace gallery
