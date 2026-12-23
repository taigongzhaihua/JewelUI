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
        .description = "在有上下限的范围内调节一个数值，例如音量。需要同时选择两个端点时用 RangeSlider。",
        .sourcePath = "samples/control_gallery/pages/slider_page.hpp",
    };

    explicit SliderPage(Dispatcher& dispatcher) : Page(dispatcher) {
        key(info.name);
        title(std::string(info.name));
        content(exampleLayout(info, {adjustVolume(), disabled()}));
    }

private:
    Property<float> volume{40.0f};
    Property<bool> coarse{false};

    DemoCase adjustVolume() {
        auto step = bind(coarse).map([](bool large) { return large ? 10.0f : 1.0f; });
        auto code = step.map([](float value) {
            return std::string("jewel::Element volumeSlider(jewel::Property<float>& volume) {\n"
                               "    using namespace jewel::properties;\n"
                               "    return jewel::Slider()\n"
                               "        | Minimum << 0.0f | Maximum << 100.0f\n"
                               "        | Step << ") + std::to_string(static_cast<int>(value)) + ".0f\n"
                               "        | Value << jewel::bindTwoWay(volume);\n"
                               "}";
        });
        return liveDemo("拖动、按键与双向绑定", std::move(code),
            Wrap().spacing(16.0f).lineSpacing(8.0f).children({
                Slider() | properties::MinWidth << 240.0f | properties::MaxWidth << 240.0f
                    | properties::Minimum << 0.0f | properties::Maximum << 100.0f
                    | properties::Step << step | properties::Value << bindTwoWay(volume),
                text(bind(volume).map([](float value) {
                    return "音量  " + std::to_string(static_cast<int>(value + 0.5f)) + "%";
                })) | properties::MaxWidth << 96.0f,
                Button("恢复 40%") | properties::Variant << subtleButtonVariant()
                    | properties::OnCommand << [this] { volume.set(40.0f); },
            }),
            demoSwitch("方向键步长从 1 改为 10", coarse),
            "聚焦滑块后按左右方向键，切换步长再试。Step 只影响键盘，指针仍可连续拖动。"
            "恢复按钮直接写入模型，滑块会跟着移动。");
    }

    DemoCase disabled() {
        return demoCase("禁用时继续显示当前值",
            "jewel::Element level = jewel::Slider()\n"
            "    | jewel::properties::Value << 60.0f\n"
            "    | jewel::properties::Enabled << false;",
            Row().children({Slider() | properties::MinWidth << 240.0f | properties::MaxWidth << 240.0f
                | properties::Value << 60.0f | properties::Enabled << false}),
            "设置 Enabled 为 false 可暂时阻止输入，不需要把数值清零。");
    }
};

} // namespace gallery
