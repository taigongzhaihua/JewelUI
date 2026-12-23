// 动画目标、画刷子通道与播放句柄（设计 05 §11，里程碑 S6.2）。
//
// 示例不创建窗口：调度器只吃"这一帧过去了多久"，因此可以像测试一样手动单步，把每一步
// 的属性取值打印出来。真实应用由帧驱动把 `FrameClock` 的时间差交给 `advance()`。

#include <jewel/animation/brush_target.hpp>
#include <jewel/animation/property_target.hpp>
#include <jewel/animation/scheduler.hpp>
#include <jewel/core/dispatcher.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/ui/controls/border.hpp>

#include <chrono>
#include <iostream>

using namespace std::chrono_literals;

namespace {

using jewel::anim::AnimationHandle;
using jewel::anim::AnimationScheduler;
using jewel::anim::Keyframe;
using jewel::Brush;
using jewel::Color;
using jewel::Border;
using jewel::Ref;

jewel::LinearGradientBrush highlightGradient() {
    jewel::LinearGradientBrush gradient;
    gradient.start = {0.0f, 0.0f};
    gradient.end = {1.0f, 0.0f};
    gradient.stops = {jewel::GradientStop{0.0f, Color::fromArgb(0xFF6750A4)},
                      jewel::GradientStop{0.35f, Color::fromArgb(0xFFB69DF8)},
                      jewel::GradientStop{1.0f, Color::fromArgb(0xFF6750A4)}};
    return gradient;
}

} // namespace

int main() {
    jewel::Dispatcher dispatcher;
    Ref<Border> card(new Border(dispatcher));
    card->setProperty(Border::BackgroundProperty, static_cast<Brush>(highlightGradient()));
    card->setProperty(jewel::Widget::OpacityProperty, 1.0f);

    AnimationScheduler scheduler;
    // 并行：不透明度走两端插值，背景渐变的第二个停靠点走关键帧（流动光效）。
    AnimationHandle handle = scheduler.start(jewel::anim::parallel(
        jewel::anim::tween((*card)[jewel::Widget::OpacityProperty], 0.0f, 1.0f, 300ms,
                           jewel::anim::OutCubic),
        jewel::anim::keyframes(
            jewel::anim::brushTarget((*card)[Border::BackgroundProperty]).stopOffset(1),
            {Keyframe<float>{0ms, 0.35f}, Keyframe<float>{300ms, 0.75f}})));
    handle.onCompleted([] { std::cout << "completed\n"; });
    handle.onStopped([](jewel::anim::StopReason reason) {
        std::cout << "stopped: "
                  << (reason == jewel::anim::StopReason::Completed ? "completed"
                                                                   : "user-or-replaced")
                  << "\n";
    });

    std::cout << "frame  opacity  stop1\n";
    for (int frame = 0; frame <= 2; ++frame) {
        const float opacity = card->getProperty(jewel::Widget::OpacityProperty);
        const Brush background = card->getProperty(Border::BackgroundProperty);
        const float stop = background.asLinearGradient() != nullptr
                               ? background.asLinearGradient()->stops[1].offset
                               : 0.0f;
        std::cout << frame * 100 << "ms   " << opacity << "      " << stop << "\n";
        if (frame < 2) {
            scheduler.advance(100ms);
        }
    }

    // 同一通道上换一段新动画：旧句柄收到 Replaced，取值不回退（此时原动画还没播完）。
    AnimationHandle replacement =
        scheduler.start(jewel::anim::tween((*card)[jewel::Widget::OpacityProperty], 0.5f, 100ms));
    std::cout << "replaced handle state: "
              << (handle.state() == jewel::anim::PlayState::Stopped ? "stopped" : "other")
              << ", new handle running: " << (replacement.isRunning() ? "yes" : "no") << "\n";

    replacement.finish();
    std::cout << "after finish: opacity = " << card->getProperty(jewel::Widget::OpacityProperty)
              << "\n";
    std::cout << "scheduler handles: " << scheduler.handleCount() << "\n";
    return 0;
}
