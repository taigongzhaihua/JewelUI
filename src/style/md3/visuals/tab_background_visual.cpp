#include <jewel/style/control_visual.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>

namespace jewel::style::md3 {
namespace {

// MD3 primary tabs 的选中指示条：3 DIP 高、底部对齐、Primary、圆角 1.5 DIP。
constexpr float kIndicatorHeight = 3.0f;
constexpr float kIndicatorCornerRadius = 1.5f;

} // namespace

// 指示条是 MD3 标签背景层的内部实现：别的包不需要指示条就什么都不画。
class Md3TabBackgroundVisual final : public TabBackgroundVisual {
public:
    explicit Md3TabBackgroundVisual(VisualHost& host)
        : host_(host),
          x_(host.createAnimatedValue(0.0f)),
          width_(host.createAnimatedValue(0.0f)) {}

    void stateChanged(const TabBackgroundView& view) override {
        if (!view.hasSelection || !(view.selected.width > 0.0f)) {
            hasSelection_ = false;
            initialized_ = false;
            target_ = Rect{};
            x_.set(0.0f);
            width_.set(0.0f);
            return;
        }
        if (!initialized_) {
            initialized_ = true;
            hasSelection_ = true;
            target_ = view.selected;
            x_.set(view.selected.x);
            width_.set(view.selected.width);
            return;
        }
        if (view.selected.x == target_.x && view.selected.width == target_.width) {
            hasSelection_ = true;
            return;
        }
        target_ = view.selected;
        hasSelection_ = true;
        // 指示条从旧标签滑到新标签：x 与宽度一起过渡（主题关闭动效时直接落位）。
        const detail::AnimMotion motion =
            detail::motionOf(view.theme, MotionToken::EmphasizedDecelerate);
        host_.animateVisual(anim::tween(x_, target_.x, motion.duration, motion.easing));
        host_.animateVisual(anim::tween(width_, target_.width, motion.duration, motion.easing));
    }

    void paint(PaintContext& context, const TabBackgroundView& view) override {
        if (!hasSelection_ || !(width_.get() > 0.0f) || !(view.bounds.height > 0.0f)) {
            return;
        }
        const float height = (std::min)(kIndicatorHeight, view.bounds.height);
        const Rect bar{view.bounds.x + x_.get(),
                       view.bounds.y + view.bounds.height - height,
                       width_.get(), height};
        const Shape shape =
            rectShape(bar, host_.resolveVisualCorners(
                               CornerRadii::uniform(kIndicatorCornerRadius)),
                      host_.resolveVisualSmoothing(CornerSmoothing{}));
        context.drawShape(shape, SolidBrush{view.theme.color(ColorRole::Primary)});
    }

private:
    VisualHost& host_;
    anim::AnimatedValue<float> x_;
    anim::AnimatedValue<float> width_;
    Rect target_;
    bool initialized_ = false;
    bool hasSelection_ = false;
};

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<TabBackgroundVisual> createTabBackgroundVisual(VisualHost& host) {
    return std::make_unique<md3::Md3TabBackgroundVisual>(host);
}

} // namespace jewel::style
