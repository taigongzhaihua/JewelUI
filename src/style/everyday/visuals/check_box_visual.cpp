#include <jewel/style/control_visual.hpp>

#include <jewel/animation/interpolation.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <optional>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 复选框（设计 10 §4.3）：框 16×16、圆角 4、边框 1，标签间距 8，命中高度
// 至少 32；未选为表面 + 边框，选中为 Primary + 对勾，混合为 Primary + 2 DIP 横线；
// hover/pressed 在框外 28×28 状态底；颜色 120ms，标记透明度 100ms。
constexpr float kBoxSize = 16.0f;
constexpr float kBoxCorner = 4.0f;
constexpr float kHaloSize = 28.0f;
constexpr float kLabelGap = 8.0f;
constexpr float kTouchHeight = 32.0f;
constexpr float kCheckSize = 12.0f;
constexpr float kCheckWidth = 2.0f;
constexpr float kDashWidth = 8.0f;
constexpr float kDashThickness = 2.0f;
constexpr std::int64_t kColorMs = 180;
constexpr std::int64_t kMarkMs = 160;

class EverydayCheckBoxVisual final : public CheckBoxVisual {
public:
    explicit EverydayCheckBoxVisual(VisualHost& host)
        : host_(host),
          feedback_(host),
          fill_(host.createAnimatedValue(0.0f)),
          mark_(host.createAnimatedValue(0.0f)),
          dash_(host.createAnimatedValue(0.0f)) {}

    TextStyle labelStyle(const CheckBoxView& view) const override;
    float leadingWidth(const CheckBoxView& view) const override;
    Size measure(const CheckBoxView& view, Size available, Size labelSize) override;
    Shape surface(const CheckBoxView& view) const override;
    void stateChanged(const CheckBoxView& view) override;
    void paint(PaintContext& context,
               const CheckBoxView& view,
               const TextLayout& label) override;

private:
    Rect boxRect(const CheckBoxView& view) const noexcept;
    Shape boxShape(const CheckBoxView& view) const;
    Shape haloShape(const CheckBoxView& view) const;
    Color containerColor(const CheckBoxView& view, float fill) const;
    Color borderColor(const CheckBoxView& view, float fill) const;
    Color markColor(const CheckBoxView& view) const;
    Color labelColor(const CheckBoxView& view) const;
    void initialize(const CheckBoxView& view);

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
    anim::AnimatedValue<float> fill_;
    anim::AnimatedValue<float> mark_;
    anim::AnimatedValue<float> dash_;
    bool initialized_ = false;
    bool filled_ = false;
    bool checked_ = false;
    bool indeterminate_ = false;
};

TextStyle EverydayCheckBoxVisual::labelStyle(const CheckBoxView& view) const {
    return detail::textStyle(host_, view.theme, TypeScale::BodyMedium,
                             SolidBrush{labelColor(view)});
}

float EverydayCheckBoxVisual::leadingWidth(const CheckBoxView& view) const {
    (void)view;
    return (kHaloSize - kBoxSize) * 0.5f + kBoxSize + kLabelGap;
}

Size EverydayCheckBoxVisual::measure(const CheckBoxView& view, Size available, Size labelSize) {
    (void)view;
    (void)available;
    return Size{leadingWidth(view) + labelSize.width,
                (std::max)(kTouchHeight, labelSize.height)};
}

Shape EverydayCheckBoxVisual::surface(const CheckBoxView& view) const {
    return rectShape(view.bounds, CornerRadii{});
}

Rect EverydayCheckBoxVisual::boxRect(const CheckBoxView& view) const noexcept {
    const float x = (kHaloSize - kBoxSize) * 0.5f;
    return Rect{x, view.bounds.y + (view.bounds.height - kBoxSize) * 0.5f, kBoxSize, kBoxSize};
}

Shape EverydayCheckBoxVisual::boxShape(const CheckBoxView& view) const {
    return detail::roundedRect(host_, boxRect(view), kBoxCorner);
}

Shape EverydayCheckBoxVisual::haloShape(const CheckBoxView& view) const {
    const float radius = kHaloSize * 0.5f;
    return rectShape(Rect{0.0f, view.bounds.y + (view.bounds.height - kHaloSize) * 0.5f,
                          kHaloSize, kHaloSize},
                     host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Color EverydayCheckBoxVisual::containerColor(const CheckBoxView& view, float fill) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledBackground(theme);
    }
    const Color idle = flatOr(
        host_.resolveVisualBackground(theme.brush(ColorRole::SurfaceContainerLowest)),
        theme.color(ColorRole::SurfaceContainerLowest));
    const Color selected = flatOr(host_.resolveVisualBackground(theme.brush(ColorRole::Primary)),
                                  theme.color(ColorRole::Primary));
    return anim::Lerp<Color>{}(idle, selected, fill);
}

Color EverydayCheckBoxVisual::borderColor(const CheckBoxView& view, float fill) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledBorder(theme);
    }
    const Color idle = theme.color(ColorRole::Outline);
    const Color selected = theme.color(ColorRole::Primary);
    return anim::Lerp<Color>{}(idle, selected, fill);
}

Color EverydayCheckBoxVisual::markColor(const CheckBoxView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledText(theme);
    }
    return flatOr(host_.resolveVisualForeground(theme.brush(ColorRole::OnPrimary)),
                  theme.color(ColorRole::OnPrimary));
}

Color EverydayCheckBoxVisual::labelColor(const CheckBoxView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledText(theme);
    }
    return flatOr(host_.resolveVisualForeground(theme.brush(ColorRole::OnSurface)),
                  theme.color(ColorRole::OnSurface));
}

void EverydayCheckBoxVisual::initialize(const CheckBoxView& view) {
    initialized_ = true;
    filled_ = view.checked || view.indeterminate;
    checked_ = view.checked;
    indeterminate_ = view.indeterminate;
    fill_.set(filled_ ? 1.0f : 0.0f);
    mark_.set(checked_ ? 1.0f : 0.0f);
    dash_.set(indeterminate_ ? 1.0f : 0.0f);
}

void EverydayCheckBoxVisual::stateChanged(const CheckBoxView& view) {
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
    if (!initialized_) {
        initialize(view);
        return;
    }
    const bool filled = view.checked || view.indeterminate;
    if (filled != filled_) {
        filled_ = filled;
        const anim::Duration ms = detail::scaledDuration(view.theme, kColorMs);
        host_.animateVisual(anim::tween(fill_, filled ? 1.0f : 0.0f, ms, detail::kEaseOutQuint));
    }
    if (view.checked != checked_) {
        checked_ = view.checked;
        const anim::Duration ms = detail::scaledDuration(view.theme, kMarkMs);
        host_.animateVisual(
            anim::tween(mark_, view.checked ? 1.0f : 0.0f, ms, detail::kEaseOutBack));
    }
    if (view.indeterminate != indeterminate_) {
        indeterminate_ = view.indeterminate;
        const anim::Duration ms = detail::scaledDuration(view.theme, kMarkMs);
        host_.animateVisual(
            anim::tween(dash_, view.indeterminate ? 1.0f : 0.0f, ms, detail::kEaseInOutSine));
    }
}

void EverydayCheckBoxVisual::paint(PaintContext& context,
                                   const CheckBoxView& view,
                                   const TextLayout& label) {
    if (!initialized_) {
        initialize(view);
    }
    const Shape halo = haloShape(view);
    const Shape box = boxShape(view);
    if (view.enabled) {
        const detail::FeedbackColors colors = detail::neutralFeedback(view.theme);
        if (detail::isHighContrast(view.theme)) {
            feedback_.paintStateLayers(context, view.theme, box, colors);
        } else {
            feedback_.paintStateLayers(context, view.theme, halo, colors);
        }
    }
    const float fill = std::clamp(fill_.get(), 0.0f, 1.0f);
    context.drawShape(box, SolidBrush{containerColor(view, fill)});
    const BorderStyle border =
        host_.resolveVisualBorder(detail::uniformBorder(borderColor(view, fill)));
    if (!border.isEmpty()) {
        context.drawBorder(box, border);
    }
    // 标记：对勾与横线按不确定进度交叉淡化。
    const float mark = std::clamp(mark_.get(), 0.0f, 1.0f);
    const float dash = std::clamp(dash_.get(), 0.0f, 1.0f);
    const Color markTint = markColor(view);
    const Rect boxRect = this->boxRect(view);
    if (mark * (1.0f - dash) > 0.0f) {
        StrokeStyle stroke;
        stroke.width = kCheckWidth;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = SolidBrush{markTint.withAlpha(markTint.a * mark * (1.0f - dash))};
        const float inset = (kBoxSize - kCheckSize) * 0.5f;
        context.drawShape(detail::checkMarkPath(Point{boxRect.x + inset, boxRect.y + inset},
                                                kCheckSize),
                          Brush::none(), stroke);
    }
    if (fill * dash > 0.0f) {
        const Rect bar{boxRect.x + (kBoxSize - kDashWidth) * 0.5f,
                       boxRect.y + (kBoxSize - kDashThickness) * 0.5f, kDashWidth,
                       kDashThickness};
        context.drawShape(detail::roundedRect(host_, bar, kDashThickness * 0.5f),
                          SolidBrush{markTint.withAlpha(markTint.a * fill * dash)});
    }
    if (label.width() > 0.0f) {
        const float labelX = leadingWidth(view);
        const float labelY = view.bounds.y + (view.bounds.height - label.height()) * 0.5f;
        context.drawText(label, Point{labelX, labelY}, SolidBrush{labelColor(view)});
    }
    if (view.enabled) {
        feedback_.paintFocus(context, view.theme, box);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<CheckBoxVisual> createCheckBoxVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayCheckBoxVisual>(host);
}

} // namespace jewel::style
