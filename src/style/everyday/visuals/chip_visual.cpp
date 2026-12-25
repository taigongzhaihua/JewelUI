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

// Everyday 芯片（设计 10 §4.4）：高 28、圆角 6、水平内距 10、默认表面 + Outline 边框；
// 选中 PrimaryContainer / OnPrimaryContainer 并显示对勾；选择过渡 120ms。
constexpr float kHorizontalPadding = 10.0f;
constexpr float kVerticalPadding = 4.0f;
constexpr float kMinHeight = 28.0f;
constexpr float kCheckSize = 14.0f;
constexpr float kCheckGap = 6.0f;
constexpr float kCheckWidth = 2.0f;
constexpr std::int64_t kSelectMs = 180;

class EverydayChipVisual final : public ChipVisual {
public:
    explicit EverydayChipVisual(VisualHost& host)
        : host_(host), feedback_(host), selected_(host.createAnimatedValue(0.0f)) {}

    Size measure(const ChipView& view, Size available, std::optional<Size> content) override;
    Shape surface(const ChipView& view) const override;
    void stateChanged(const ChipView& view) override;
    void paint(PaintContext& context, const ChipView& view) override;
    void pressed(const ChipView& view, Point position) override;
    void released(const ChipView& view) override;

private:
    detail::FeedbackColors feedbackFor(const ChipView& view) const;
    Color containerColor(const ChipView& view, float selected) const;
    Color contentColor(const ChipView& view, float selected) const;
    BorderStyle tokenBorder(const ChipView& view) const;
    TextLayout labelLayout(const ChipView& view, float width, const Color& color) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
    anim::AnimatedValue<float> selected_;
    bool checked_ = false;
};

detail::FeedbackColors EverydayChipVisual::feedbackFor(const ChipView& view) const {
    return view.checked ? detail::selectedFeedback(view.theme)
                        : detail::neutralFeedback(view.theme);
}

Shape EverydayChipVisual::surface(const ChipView& view) const {
    return detail::roundedRect(host_, view.theme, view.bounds, ShapeScale::Small);
}

Color EverydayChipVisual::containerColor(const ChipView& view, float selected) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledBackground(theme);
    }
    const Color idle = flatOr(
        host_.resolveVisualBackground(theme.brush(ColorRole::SurfaceContainerLowest)),
        theme.color(ColorRole::SurfaceContainerLowest));
    const Color active =
        flatOr(host_.resolveVisualBackground(theme.brush(ColorRole::PrimaryContainer)),
               theme.color(ColorRole::PrimaryContainer));
    return anim::Lerp<Color>{}(idle, active, selected);
}

Color EverydayChipVisual::contentColor(const ChipView& view, float selected) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledText(theme);
    }
    const Color idle = flatOr(host_.resolveVisualForeground(theme.brush(ColorRole::OnSurface)),
                              theme.color(ColorRole::OnSurface));
    const Color active =
        flatOr(host_.resolveVisualForeground(theme.brush(ColorRole::OnPrimaryContainer)),
               theme.color(ColorRole::OnPrimaryContainer));
    const Color mixed = anim::Lerp<Color>{}(idle, active, selected);
    return detail::stateContentColor(theme, view.pressed, feedbackFor(view), mixed);
}

BorderStyle EverydayChipVisual::tokenBorder(const ChipView& view) const {
    if (!view.enabled) {
        return detail::uniformBorder(detail::disabledBorder(view.theme));
    }
    return detail::uniformBorder(view.theme.color(ColorRole::Outline));
}

TextLayout EverydayChipVisual::labelLayout(const ChipView& view,
                                           float width,
                                           const Color& color) const {
    TextStyle style = detail::textStyle(host_, view.theme, TypeScale::LabelLarge,
                                        SolidBrush{color});
    style.wrapping = TextWrapping::NoWrap;
    return TextLayout::create(view.text, style, width, view.dpiScale);
}

Size EverydayChipVisual::measure(const ChipView& view,
                                 Size available,
                                 std::optional<Size> content) {
    const float markWidth = view.checked ? kCheckSize + kCheckGap : 0.0f;
    const float inset = 2.0f * kHorizontalPadding + markWidth;
    Size desired;
    if (content.has_value()) {
        desired = *content;
    } else {
        const TextLayout natural = labelLayout(view, 0.0f, contentColor(view, 1.0f));
        const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
        const float room = bounded > 0.0f ? (std::max)(bounded - inset, 0.0f) : natural.width();
        const float labelWidth = (std::min)(natural.width(), room);
        const float height = natural.height() <= kMinHeight
                                 ? kMinHeight
                                 : natural.height() + 2.0f * kVerticalPadding;
        desired = Size{labelWidth + inset, height};
    }
    return Size{desired.width, (std::max)(desired.height, kMinHeight)};
}

void EverydayChipVisual::stateChanged(const ChipView& view) {
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
    if (view.checked != checked_) {
        checked_ = view.checked;
        const anim::Duration ms = detail::scaledDuration(view.theme, kSelectMs);
        host_.animateVisual(
            anim::tween(selected_, view.checked ? 1.0f : 0.0f, ms, detail::kEaseOutQuint));
    }
}

void EverydayChipVisual::pressed(const ChipView& view, Point position) {
    feedback_.pressed(view.theme, position);
}

void EverydayChipVisual::released(const ChipView& view) {
    feedback_.released(view.theme);
}

void EverydayChipVisual::paint(PaintContext& context, const ChipView& view) {
    const Shape bounds = surface(view);
    const float selected = std::clamp(selected_.get(), 0.0f, 1.0f);
    const ShadowStyle explicitShadow = host_.resolveVisualShadow(ShadowStyle{});
    if (!explicitShadow.isEmpty()) {
        context.drawShadow(bounds, explicitShadow);
    }
    const Brush fill = host_.resolveVisualBackground(SolidBrush{containerColor(view, selected)});
    if (!fill.isNone()) {
        context.drawShape(bounds, fill);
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
    const float innerX = view.bounds.x + kHorizontalPadding;
    const float innerWidth = (std::max)(view.bounds.width - 2.0f * kHorizontalPadding, 0.0f);
    const Color foreground = contentColor(view, selected);
    const TextLayout label = labelLayout(view, innerWidth, foreground);
    const float inkWidth = (std::min)(labelLayout(view, 0.0f, foreground).width(), innerWidth);
    const float markWidth = view.checked ? kCheckSize + kCheckGap : 0.0f;
    const float start = innerX + (innerWidth - (markWidth + inkWidth)) * 0.5f;
    if (view.checked && selected > 0.0f) {
        StrokeStyle stroke;
        stroke.width = kCheckWidth;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = SolidBrush{foreground.withAlpha(foreground.a * selected)};
        const float checkY = view.bounds.y + (view.bounds.height - kCheckSize) * 0.5f;
        context.drawShape(detail::checkMarkPath(Point{start, checkY}, kCheckSize), Brush::none(),
                          stroke);
    }
    if (!view.text.empty()) {
        const Point origin{start + markWidth,
                           view.bounds.y + (view.bounds.height - label.height()) * 0.5f};
        context.drawText(label, origin, SolidBrush{foreground});
    }
    if (view.enabled) {
        feedback_.paintFocus(context, view.theme, bounds);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<ChipVisual> createChipVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayChipVisual>(host);
}

} // namespace jewel::style
