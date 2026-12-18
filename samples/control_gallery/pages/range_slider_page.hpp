#pragma once

#include <jewel/ui/controls/range_slider.hpp>

#include "../control_page.hpp"

namespace gallery {

class RangeSliderPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "RangeSlider",
        .group = "输入",
        .description = "拖动两个滑块，或按 Tab 切换当前端点。",
        .code = "RangeSlider().low(25.0f).high(75.0f)",
    };

    explicit RangeSliderPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<float> rangeLow{25.0f};
    Property<float> rangeHigh{75.0f};

    Computed<std::string> caption = computed([this] {
        return std::string("区间：" + std::to_string(static_cast<int>(rangeLow.get())) + "–" +
                           std::to_string(static_cast<int>(rangeHigh.get())));
    });

    Element preview() {
        return Row().spacing(16.0f).children({
            Element(RangeSlider())
                .withProperty(Widget::MinWidthKey, 240.0f)
                .withProperty(Widget::MaxWidthKey, 240.0f)
                .withBinding(RangeSlider::LowKey, bindTwoWay(rangeLow))
                .withBinding(RangeSlider::HighKey, bindTwoWay(rangeHigh)),
            text(bind(caption)),
        });
    }
};

} // namespace gallery
