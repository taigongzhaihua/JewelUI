#include <jewel/style/control_visual.hpp>

#include <jewel/animation/interpolation.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <optional>
#include <string_view>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 切换按钮（设计 10 §4.2）：默认 `normal`，另有 `subtle`；未选沿对应按钮，
// 选中用 PrimaryContainer / OnPrimaryContainer 并带对勾；选择过渡 120ms。
constexpr float kHorizontalPadding = 12.0f;
constexpr float kVerticalPadding = 6.0f;
constexpr float kMinHeight = 32.0f;
constexpr float kMinWidth = 64.0f;
constexpr float kCheckSize = 14.0f;
constexpr float kCheckGap = 6.0f;
constexpr float kCheckWidth = 2.0f;
constexpr std::int64_t kSelectMs = 220;

bool isSubtle(const ToggleButtonView& view) noexcept {
    return view.variant == "subtle";
}

class EverydayToggleButtonVisual final : public ToggleButtonVisual {
public:
    explicit EverydayToggleButtonVisual(VisualHost& host)
        : host_(host), feedback_(host), selected_(host.createAnimatedValue(0.0f)) {}

    Size measure(const ToggleButtonView& view,
                 Size available,
                 std::optional<Size> content) override;
    Shape surface(const ToggleButtonView& view) const override;
    void stateChanged(const ToggleButtonView& view) override;
    void paint(PaintContext& context, const ToggleButtonView& view) override;
    void pressed(const ToggleButtonView& view, Point position) override;
    void released(const ToggleButtonView& view) override;

private:
    Rect innerBox(const ToggleButtonView& view) const noexcept;
    Color containerColor(const ToggleButtonView& view, float selected) const;
    Color contentColor(const ToggleButtonView& view, float selected) const;
    BorderStyle tokenBorder(const ToggleButtonView& view) const;
    detail::FeedbackColors feedbackFor(const ToggleButtonView& view) const;
    TextLayout labelLayout(const ToggleButtonView& view, float width) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
    anim::AnimatedValue<float> selected_;
    bool checked_ = false;
};

Rect EverydayToggleButtonVisual::innerBox(const ToggleButtonView& view) const noexcept {
    const Rect& padding = view.contentBounds;
    return Rect{padding.x + kHorizontalPadding,
                padding.y + kVerticalPadding,
                (std::max)(padding.width - 2.0f * kHorizontalPadding, 0.0f),
                (std::max)(padding.height - 2.0f * kVerticalPadding, 0.0f)};
}

Shape EverydayToggleButtonVisual::surface(const ToggleButtonView& view) const {
    return detail::roundedRect(host_, view.theme, view.bounds, ShapeScale::Small);
}

detail::FeedbackColors EverydayToggleButtonVisual::feedbackFor(
    const ToggleButtonView& view) const {
    return view.checked ? detail::selectedFeedback(view.theme)
                        : detail::neutralFeedback(view.theme);
}

Color EverydayToggleButtonVisual::containerColor(const ToggleButtonView& view,
                                                 float selected) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        if (isSubtle(view) && !view.checked) {
            return Color{0.0f, 0.0f, 0.0f, 0.0f};
        }
        return detail::disabledBackground(theme);
    }
    const Color idle = isSubtle(view) ? Color{0.0f, 0.0f, 0.0f, 0.0f}
                                      : theme.color(ColorRole::SurfaceContainerLowest);
    return anim::Lerp<Color>{}(idle, theme.color(ColorRole::PrimaryContainer), selected);
}

Color EverydayToggleButtonVisual::contentColor(const ToggleButtonView& view,
                                               float selected) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledText(theme);
    }
    const Color normal = flatOr(host_.resolveVisualForeground(theme.brush(ColorRole::OnSurface)),
                                theme.color(ColorRole::OnSurface));
    const Color selectedColor =
        flatOr(host_.resolveVisualForeground(theme.brush(ColorRole::OnPrimaryContainer)),
               theme.color(ColorRole::OnPrimaryContainer));
    const Color mixed = anim::Lerp<Color>{}(normal, selectedColor, selected);
    return detail::stateContentColor(theme, view.pressed, feedbackFor(view), mixed);
}

BorderStyle EverydayToggleButtonVisual::tokenBorder(const ToggleButtonView& view) const {
    if (!view.enabled) {
        if (isSubtle(view) && !view.checked) {
            return BorderStyle{};
        }
        return detail::uniformBorder(detail::disabledBorder(view.theme));
    }
    if (isSubtle(view)) {
        return BorderStyle{};
    }
    // 选中态没有边框：边框在 120ms 内随选中进度淡出。
    const float alpha = 1.0f - std::clamp(selected_.get(), 0.0f, 1.0f);
    if (!(alpha > 0.0f)) {
        return BorderStyle{};
    }
    return detail::uniformBorder(view.theme.color(ColorRole::Outline).withAlpha(alpha));
}

TextLayout EverydayToggleButtonVisual::labelLayout(const ToggleButtonView& view,
                                                   float width) const {
    TextStyle style = detail::textStyle(host_, view.theme, TypeScale::LabelLarge,
                                        SolidBrush{contentColor(view, selected_.get())});
    style.wrapping = TextWrapping::NoWrap;
    return TextLayout::create(view.text, style, width, view.dpiScale);
}

Size EverydayToggleButtonVisual::measure(const ToggleButtonView& view,
                                         Size available,
                                         std::optional<Size> content) {
    const float markWidth = view.checked ? kCheckSize + kCheckGap : 0.0f;
    const float inset = 2.0f * kHorizontalPadding + markWidth;
    Size desired;
    if (content.has_value()) {
        desired = *content;
    } else {
        const TextLayout natural = labelLayout(view, 0.0f);
        const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
        const float room = bounded > 0.0f ? (std::max)(bounded - inset, 0.0f) : natural.width();
        const float labelWidth = (std::min)(natural.width(), room);
        desired = Size{labelWidth + inset,
                       (std::max)(natural.height() + 2.0f * kVerticalPadding, kMinHeight)};
    }
    return Size{(std::max)(desired.width, kMinWidth), (std::max)(desired.height, kMinHeight)};
}

void EverydayToggleButtonVisual::stateChanged(const ToggleButtonView& view) {
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
    if (view.checked != checked_) {
        checked_ = view.checked;
        const anim::Duration ms = detail::scaledDuration(view.theme, kSelectMs);
        host_.animateVisual(
            anim::tween(selected_, view.checked ? 1.0f : 0.0f, ms, detail::kSpringSnappy));
    }
}

void EverydayToggleButtonVisual::pressed(const ToggleButtonView& view, Point position) {
    feedback_.pressed(view.theme, position);
}

void EverydayToggleButtonVisual::released(const ToggleButtonView& view) {
    feedback_.released(view.theme);
}

void EverydayToggleButtonVisual::paint(PaintContext& context, const ToggleButtonView& view) {
    const Shape bounds = surface(view);
    const float selected = std::clamp(selected_.get(), 0.0f, 1.0f);
    const ShadowStyle explicitShadow = host_.resolveVisualShadow(ShadowStyle{});
    if (!explicitShadow.isEmpty()) {
        context.drawShadow(bounds, explicitShadow);
    }
    const Color fill = containerColor(view, selected);
    if (fill.a > 0.0f) {
        context.drawShape(bounds, host_.resolveVisualBackground(SolidBrush{fill}));
    }
    const detail::FeedbackColors colors = feedbackFor(view);
    if (view.enabled) {
        feedback_.paintStateLayers(context, view.theme, bounds, colors);
        feedback_.paintRipple(context, view.theme, bounds, view.bounds, colors);
    }
    const BorderStyle border = host_.resolveVisualBorder(tokenBorder(view));
    if (!border.isEmpty()) {
        context.drawBorder(bounds, border);
    }
    if (view.enabled) {
        feedback_.paintFocus(context, view.theme, bounds);
    }
    const Rect inner = innerBox(view);
    const TextLayout label = labelLayout(view, inner.width);
    const float inkWidth = (std::min)(labelLayout(view, 0.0f).width(), inner.width);
    const float markWidth = view.checked ? kCheckSize + kCheckGap : 0.0f;
    const float groupWidth = markWidth + inkWidth;
    const float start = inner.x + (inner.width - groupWidth) * 0.5f;
    const Color foreground = contentColor(view, selected);
    if (view.checked) {
        StrokeStyle stroke;
        stroke.width = kCheckWidth;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = SolidBrush{foreground.withAlpha(foreground.a * selected)};
        const float y = view.bounds.y + (view.bounds.height - kCheckSize) * 0.5f;
        context.drawShape(detail::checkMarkPath(Point{start, y}, kCheckSize), Brush::none(),
                          stroke);
    }
    if (!view.text.empty()) {
        const Point origin{start + markWidth,
                           view.bounds.y + (view.bounds.height - label.height()) * 0.5f};
        context.drawText(label, origin, SolidBrush{foreground});
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<ToggleButtonVisual> createToggleButtonVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayToggleButtonVisual>(host);
}

} // namespace jewel::style
