#pragma once

#include <jewel/ui/controls/slider.hpp>
#include <jewel/ui/properties.hpp>

#include "../control_page.hpp"

namespace gallery {

class SliderPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Slider",
        .group = "输入",
        .description = "演示数值绑定、范围与禁用状态。",
        .sourcePath = "samples/control_gallery/pages/slider_page.hpp",
    };

    explicit SliderPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, examples()));
    }

private:
    Property<float> volume{42.0f};

    Computed<std::string> caption = computed(
        [this] { return std::string("音量：" + std::to_string(static_cast<int>(volume.get()))); });

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "数值绑定",
                "Slider()\n"
                "    | properties::Value << bindTwoWay(volume)",
                Row().spacing(16.0f).children({
                    Slider()
                        | properties::MinWidth << 240.0f
                        | properties::MaxWidth << 240.0f
                        | properties::Value << bindTwoWay(volume),
                    text(bind(caption)),
                }),
                "拖动或用方向键调整数值，并写回绑定属性。"),
            demoCase(
                "范围与步进",
                "Slider()\n"
                "    | properties::Minimum << 0.0f\n"
                "    | properties::Maximum << 100.0f\n"
                "    | properties::Step << 5.0f\n"
                "    | properties::Value << 60.0f",
                Row().spacing(16.0f).children({
                    Slider()
                        | properties::MinWidth << 240.0f
                        | properties::MaxWidth << 240.0f
                        | properties::Minimum << 0.0f
                        | properties::Maximum << 100.0f
                        | properties::Step << 5.0f
                        | properties::Value << 60.0f,
                    text("最小值 0 / 最大值 100 / 步长 5", Scale::BodyMedium),
                }),
                "范围与步长决定键盘和指针调节的粒度。"),
            demoCase("禁用状态",
                     "Slider()\n"
                     "    | properties::Value << 60.0f\n"
                     "    | properties::Enabled << false",
                     Row().spacing(16.0f).children({
                         Slider()
                             | properties::MinWidth << 240.0f
                             | properties::MaxWidth << 240.0f
                             | properties::Value << 60.0f
                             | properties::Enabled << false,
                     }),
                     "禁用滑块保留当前值但不响应输入。"),
        };
    }
};

} // namespace gallery
