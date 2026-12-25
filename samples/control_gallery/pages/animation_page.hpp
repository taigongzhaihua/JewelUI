#pragma once

#include <jewel/animation/easing.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/animation/scheduler.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/ui/controls/progress_bar.hpp>
#include <jewel/ui/controls/slider.hpp>
#include <jewel/ui/window.hpp>

#include <chrono>
#include <string>

#include "../control_page.hpp"

namespace gallery {

class AnimationPage final : public jewel::Page {
public:
    static constexpr PageInfo info{
        .name = "Animation",
        .group = "框架",
        .description = "演示 AnimationScheduler、缓动曲线、弹簧、PropertyTarget 与播放句柄控制。",
        .sourcePath = "samples/control_gallery/pages/animation_page.hpp",
    };

    explicit AnimationPage(Dispatcher& dispatcher) : jewel::Page(dispatcher) {
        key(info.name);
        title("动效曲线");
        content(exampleLayout(info, examples()));
    }

    ~AnimationPage() override {
        if (handle_.isValid()) {
            handle_.cancel();
        }
    }

private:
    Property<float> progress_{0.0f};
    Property<float> durationMs_{600.0f};
    Property<std::string> easingName_{"OutCubic"};
    int channelTag_ = 0;
    anim::AnimationHandle handle_;

    void play(anim::Easing easing, std::string name) {
        progress_.set(0.0f);
        easingName_.set(std::move(name));
        Window* window = Application::current().activeWindow();
        if (window == nullptr || window->animationScheduler() == nullptr) {
            progress_.set(100.0f);
            return;
        }
        const int duration = static_cast<int>(durationMs_.get());
        anim::PropertyTarget<float> target(
            [this] { return progress_.get(); },
            [this](const float& value) { progress_.set(value); },
            anim::ChannelId{this, &channelTag_, 0});
        handle_ = window->animationScheduler()->start(anim::tween(
            target, 0.0f, 100.0f, std::chrono::milliseconds(duration), easing));
    }

    void stop() {
        if (handle_.isValid()) {
            handle_.cancel();
        }
        easingName_.set("已取消");
    }

    Element preview() {
        return Column() | Spacing << 14.0f | Children << Elements{
            Wrap() | Spacing << 10.0f | Children << Elements{
                Button("OutCubic · 缓出") | Variant << actionButtonVariant()
                    | OnCommand << [this] { play(anim::OutCubic, "OutCubic"); },
                Button("InOutCubic · 缓入缓出") | Variant << actionButtonVariant()
                    | OnCommand << [this] { play(anim::InOutCubic, "InOutCubic"); },
                Button("OutBack · 轻回弹") | Variant << actionButtonVariant()
                    | OnCommand << [this] { play(anim::OutBack, "OutBack"); },
                Button("Spring · 弹簧") | Variant << actionButtonVariant()
                    | OnCommand << [this] {
                          play(anim::Easing::spring(240.0f, 21.0f), "Spring(240, 21)");
                      },
                Button("暂停") | Variant << subtleButtonVariant()
                    | OnCommand << [this] {
                          if (handle_.isValid()) {
                              handle_.pause();
                          }
                      },
                Button("继续") | Variant << subtleButtonVariant()
                    | OnCommand << [this] {
                          if (handle_.isValid()) {
                              handle_.resume();
                          }
                      },
                Button("反向") | Variant << subtleButtonVariant()
                    | OnCommand << [this] {
                          if (handle_.isValid()) {
                              handle_.reverse();
                          }
                      },
                Button("取消") | Variant << subtleButtonVariant()
                    | OnCommand << [this] { stop(); },
            },
            ProgressBar() | Minimum << 0.0f | Maximum << 100.0f | Value << bind(progress_)
                | MinWidth << 420.0f | MaxWidth << 420.0f
                | properties::HorizontalAlignment << HorizontalAlignment::Left,
            Row() | Spacing << 12.0f | Children << Elements{
                text("时长", Scale::BodySmall) | MinWidth << 44.0f,
                Slider() | MinWidth << 220.0f | MaxWidth << 220.0f | Minimum << 200.0f
                    | Maximum << 1500.0f | properties::Step << 100.0f | Value << bindTwoWay(durationMs_),
                text(bind(durationMs_).map([](float value) {
                         return std::to_string(static_cast<int>(value)) + " ms";
                     }),
                     Scale::BodySmall) | MinWidth << 64.0f,
            },
            text(bind(easingName_).map([](const std::string& name) {
                     return "当前曲线：" + name;
                 }),
                 Scale::TitleMedium),
            TextBlock("窗口的 AnimationScheduler 跟随帧循环推进；PropertyTarget 把动画值写回页面模型，"
                      "再由绑定刷新进度条。点击其他曲线会替换同一通道上的旧动画。")
                | Wrapping << TextWrapping::Wrap
                | properties::TypeScale << Scale::BodySmall,
        };
    }

    std::vector<DemoCase> examples() {
        return {
            demoCase(
                "缓动曲线与播放控制",
                "Property<float> progress{0.0f};\n"
                "anim::AnimationHandle handle;\n"
                "Window* window = Application::current().activeWindow();\n"
                "anim::PropertyTarget<float> target(\n"
                "    [&] { return progress.get(); },\n"
                "    [&](const float& value) { progress.set(value); },\n"
                "    anim::ChannelId{this, &channelTag, 0});\n"
                "handle = window->animationScheduler()->start(anim::tween(\n"
                "    target, 0.0f, 100.0f, std::chrono::milliseconds(600), anim::OutCubic));\n"
                "// 句柄支持 pause() / resume() / reverse() / cancel()",
                preview(),
                "对比线性以外的曲线：OutCubic 快起慢停，InOutCubic 两端柔顺，OutBack 带轻微越界，"
                "Spring 用阻尼振子收敛。取消保留当前值而不回弹。"),
        };
    }
};

} // namespace gallery
