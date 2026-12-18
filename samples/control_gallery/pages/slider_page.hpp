#pragma once

#include <jewel/ui/controls/slider.hpp>

#include "../control_page.hpp"

namespace gallery {

class SliderPage final : public Page {
public:
    static constexpr PageInfo info{
        .name = "Slider",
        .group = "输入",
        .description = "拖动滑块或用方向键调节音量。",
        .code = "Slider().value(42.0f)",
    };

    explicit SliderPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, preview()));
    }

private:
    Property<float> volume{42.0f};

    Computed<std::string> caption = computed(
        [this] { return std::string("音量：" + std::to_string(static_cast<int>(volume.get()))); });

    Element preview() {
        return Row().spacing(16.0f).children({
            Element(Slider())
                .withProperty(Widget::MinWidthKey, 240.0f)
                .withProperty(Widget::MaxWidthKey, 240.0f)
                .withBinding(Slider::ValueKey, bindTwoWay(volume)),
            text(bind(caption)),
        });
    }
};

} // namespace gallery
