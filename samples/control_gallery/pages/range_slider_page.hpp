#pragma once

#include <jewel/ui/controls/range_slider.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class RangeSliderPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "RangeSlider",
        .group = "输入",
        .description = "演示双端点区间选择、初始范围与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/range_slider_page.hpp",
    };

    explicit RangeSliderPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<float> rangeLow{25.0f};
    Property<float> rangeHigh{75.0f};

    Computed<std::string> caption = computed([this] {
        return std::string("区间：" + std::to_string(static_cast<int>(rangeLow.get())) + "–" +
                           std::to_string(static_cast<int>(rangeHigh.get())));
    });

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "区间选择",
                "RangeSlider()\n"
                "    | properties::Low << bindTwoWay(rangeLow)\n"
                "    | properties::High << bindTwoWay(rangeHigh)",
                Row().spacing(16.0f).children({
                    RangeSlider()
                        | properties::MinWidth << 240.0f
                        | properties::MaxWidth << 240.0f
                        | properties::Low << bindTwoWay(rangeLow)
                        | properties::High << bindTwoWay(rangeHigh),
                    text(bind(caption)),
                }),
                "两个端点共同表达一个有序区间，Tab 可切换活动端点。"),
            demoCase(
                "初始范围",
                "RangeSlider()\n"
                "    | properties::Low << 20.0f\n"
                "    | properties::High << 80.0f",
                Row().spacing(16.0f).children({
                    RangeSlider()
                        | properties::MinWidth << 240.0f
                        | properties::MaxWidth << 240.0f
                        | properties::Low << 20.0f
                        | properties::High << 80.0f,
                    text("初始区间：20–80", Scale::BodyMedium),
                }),
                "直接设置下界与上界。"),
            demoCase("禁用状态",
                     "RangeSlider()\n"
                     "    | properties::Enabled << false",
                     Row().spacing(16.0f).children({
                         RangeSlider()
                             | properties::MinWidth << 240.0f
                             | properties::MaxWidth << 240.0f
                             | properties::Low << 25.0f
                             | properties::High << 75.0f
                             | properties::Enabled << false,
                     }),
                     "禁用后不响应拖动与键盘调节。"),
        };
    }
};

} // namespace gallery
