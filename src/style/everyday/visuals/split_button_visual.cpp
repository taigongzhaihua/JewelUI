#include <jewel/style/control_visual.hpp>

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

// Everyday 分裂按钮（设计 10 §4.2）：高 32、箭头区宽 28、分隔线 1、外圆角 6；
// variant `normal`（空）、`primary`、`danger`；分别对主区/箭头区绘制 hover/pressed，
// 展开状态保持箭头区高亮；按现有键盘模型显示焦点。
constexpr float kHorizontalPadding = 12.0f;
constexpr float kVerticalPadding = 6.0f;
constexpr float kMinHeight = 32.0f;
constexpr float kMinWidth = 64.0f;
constexpr float kArrowSegmentWidth = 28.0f;
constexpr float kArrowSize = 12.0f;
constexpr float kRadius = 6.0f;

enum class Variant : int {
    Normal = 0,
    Primary = 1,
    Danger = 2,
};

Variant variantOf(const SplitButtonView& view) noexcept {
    if (view.variant == "primary") {
        return Variant::Primary;
    }
    if (view.variant == "danger") {
        return Variant::Danger;
    }
    return Variant::Normal;
}

struct SplitRoles {
    ColorRole container;
    ColorRole content;
    std::optional<ColorRole> border;
};

SplitRoles rolesOf(const SplitButtonView& view) {
    switch (variantOf(view)) {
    case Variant::Primary:
        return SplitRoles{ColorRole::Primary, ColorRole::OnPrimary, std::nullopt};
    case Variant::Danger:
        return SplitRoles{ColorRole::Error, ColorRole::OnError, std::nullopt};
    case Variant::Normal:
        break;
    }
    return SplitRoles{ColorRole::SurfaceContainerLowest, ColorRole::OnSurface, ColorRole::Outline};
}

detail::FeedbackColors feedbackOf(const SplitButtonView& view) {
    switch (variantOf(view)) {
    case Variant::Primary:
        return detail::primarySolidFeedback(view.theme);
    case Variant::Danger:
        return detail::dangerSolidFeedback(view.theme);
    case Variant::Normal:
        break;
    }
    return detail::neutralFeedback(view.theme);
}

class EverydaySplitButtonVisual final : public SplitButtonVisual {
public:
    explicit EverydaySplitButtonVisual(VisualHost& host)
        : host_(host), mainFeedback_(host), menuFeedback_(host) {}

    Size measure(const SplitButtonView& view, Size available) override;
    Shape surface(const SplitButtonView& view) const override;
    int segmentAt(const SplitButtonView& view, Point position) const override;
    void stateChanged(const SplitButtonView& view) override;
    void pressed(const SplitButtonView& view, Point position) override;
    void released(const SplitButtonView& view) override;
    void paint(PaintContext& context, const SplitButtonView& view) override;

private:
    float mainWidth(const SplitButtonView& view) const noexcept;
    TextLayout labelLayout(const SplitButtonView& view, float width, Color color) const;
    Color contentColor(const SplitButtonView& view, int segment) const;

    VisualHost& host_;
    detail::InteractionFeedback mainFeedback_;
    detail::InteractionFeedback menuFeedback_;
};

float EverydaySplitButtonVisual::mainWidth(const SplitButtonView& view) const noexcept {
    return (std::max)(view.bounds.width - kArrowSegmentWidth, 0.0f);
}

TextLayout EverydaySplitButtonVisual::labelLayout(const SplitButtonView& view,
                                                  float width,
                                                  Color color) const {
    TextStyle style =
        detail::textStyle(host_, view.theme, TypeScale::LabelLarge, SolidBrush{color});
    style.wrapping = TextWrapping::NoWrap;
    return TextLayout::create(view.text, style, width, view.dpiScale);
}

Color EverydaySplitButtonVisual::contentColor(const SplitButtonView& view, int segment) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledText(theme);
    }
    const SplitRoles roles = rolesOf(view);
    const bool pressed = segment == SplitButtonView::kMainSegment
                             ? view.pressedSegment == SplitButtonView::kMainSegment
                             : view.pressedSegment == SplitButtonView::kMenuSegment;
    const Color base = detail::flatOr(
        segment == SplitButtonView::kMainSegment
            ? host_.resolveVisualForeground(theme.brush(roles.content))
            : theme.brush(roles.content),
        theme.color(roles.content));
    return detail::stateContentColor(theme, pressed, feedbackOf(view), base);
}

int EverydaySplitButtonVisual::segmentAt(const SplitButtonView& view, Point position) const {
    if (!view.bounds.contains(position)) {
        return SplitButtonView::kNoSegment;
    }
    const float splitX = view.bounds.x + mainWidth(view);
    return position.x < splitX ? SplitButtonView::kMainSegment : SplitButtonView::kMenuSegment;
}

Shape EverydaySplitButtonVisual::surface(const SplitButtonView& view) const {
    return detail::roundedRect(host_, view.theme, view.bounds, kRadius);
}

Size EverydaySplitButtonVisual::measure(const SplitButtonView& view, Size available) {
    const TextLayout natural =
        labelLayout(view, 0.0f, view.theme.color(rolesOf(view).content));
    float width = natural.width() + 2.0f * kHorizontalPadding + kArrowSegmentWidth;
    width = (std::max)(width, kMinWidth + kArrowSegmentWidth);
    if (std::isfinite(available.width)) {
        width = (std::min)(width, (std::max)(available.width, 0.0f));
    }
    const float height =
        (std::max)(kMinHeight, natural.height() + 2.0f * kVerticalPadding);
    return Size{width, height};
}

void EverydaySplitButtonVisual::stateChanged(const SplitButtonView& view) {
    mainFeedback_.stateChanged(view.theme, view.enabled,
                               view.hoveredSegment == SplitButtonView::kMainSegment,
                               view.pressedSegment == SplitButtonView::kMainSegment, false);
    menuFeedback_.stateChanged(
        view.theme, view.enabled,
        view.hoveredSegment == SplitButtonView::kMenuSegment || view.open,
        view.pressedSegment == SplitButtonView::kMenuSegment, view.focused);
}

void EverydaySplitButtonVisual::pressed(const SplitButtonView& view, Point position) {
    if (segmentAt(view, position) == SplitButtonView::kMenuSegment) {
        menuFeedback_.pressed(view.theme, position);
    } else {
        mainFeedback_.pressed(view.theme, position);
    }
}

void EverydaySplitButtonVisual::released(const SplitButtonView& view) {
    mainFeedback_.released(view.theme);
    menuFeedback_.released(view.theme);
}

void EverydaySplitButtonVisual::paint(PaintContext& context, const SplitButtonView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    const SplitRoles roles = rolesOf(view);
    const Shape outer = surface(view);
    const ShadowStyle explicitShadow = host_.resolveVisualShadow(ShadowStyle{});
    if (!explicitShadow.isEmpty()) {
        context.drawShadow(outer, explicitShadow);
    }
    const ColorRole containerRole =
        view.enabled ? roles.container : ColorRole::SurfaceContainerLow;
    if (!view.enabled) {
        const Brush disabled = host_.resolveVisualBackground(SolidBrush{detail::disabledBackground(theme)});
        if (!disabled.isNone()) {
            context.drawShape(outer, disabled);
        }
    } else if (roles.container == ColorRole::Primary) {
        detail::paintAccent(context, host_, theme, outer, false);
    } else if (roles.container == ColorRole::Error) {
        detail::paintAccent(context, host_, theme, outer, true);
    } else {
        detail::paintSurface(context, host_, theme, outer, containerRole);
    }
    const float splitX = bounds.x + mainWidth(view);
    const Rect mainRect{bounds.x, bounds.y, mainWidth(view), bounds.height};
    const Rect menuRect{splitX, bounds.y, bounds.width - mainWidth(view), bounds.height};
    const Shape mainShape = detail::roundedRect(host_, mainRect, kRadius);
    const Shape menuShape = detail::roundedRect(host_, menuRect, kRadius);
    const detail::FeedbackColors colors = feedbackOf(view);
    if (view.enabled) {
        mainFeedback_.paintStateLayers(context, theme, mainShape, colors);
        menuFeedback_.paintStateLayers(context, theme, menuShape, colors);
        mainFeedback_.paintRipple(context, theme, mainShape, mainRect, colors);
        menuFeedback_.paintRipple(context, theme, menuShape, menuRect, colors);
    }
    const Color divider = view.enabled ? theme.color(roles.content).withAlpha(0.22f)
                                       : detail::disabledBorder(theme);
    context.drawShape(
        rectShape(Rect{splitX - 0.5f, bounds.y + 6.0f, detail::kStroke,
                       (std::max)(bounds.height - 12.0f, 0.0f)},
                  CornerRadii{}, CornerSmoothing{}),
        SolidBrush{divider});
    if (roles.border.has_value() && view.enabled) {
        BorderStyle border = detail::uniformBorder(theme.color(*roles.border), detail::kStroke);
        if (const BorderStyle resolved = host_.resolveVisualBorder(border); !resolved.isEmpty()) {
            context.drawBorder(outer, resolved);
        }
    }
    if (view.enabled) {
        menuFeedback_.paintFocus(context, theme, outer);
    }
    if (!view.text.empty()) {
        const Color labelTint = contentColor(view, SplitButtonView::kMainSegment);
        const float innerWidth = (std::max)(mainRect.width - 2.0f * kHorizontalPadding, 0.0f);
        const TextLayout natural = labelLayout(view, 0.0f, labelTint);
        const float inkWidth = (std::min)(natural.width(), innerWidth);
        const Point origin{mainRect.x + (mainRect.width - inkWidth) * 0.5f,
                           mainRect.y +
                               (std::max)((mainRect.height - natural.height()) * 0.5f, 0.0f)};
        context.drawText(labelLayout(view, innerWidth, labelTint), origin, SolidBrush{labelTint});
    }
    const Color arrowTint = contentColor(view, SplitButtonView::kMenuSegment);
    const Rect arrowBox{menuRect.x + (menuRect.width - kArrowSize) * 0.5f,
                        menuRect.y + (menuRect.height - kArrowSize) * 0.5f, kArrowSize,
                        kArrowSize};
    detail::drawChevron(context, arrowBox, kArrowSize * 0.5f,
                        view.open ? detail::ChevronDirection::Up : detail::ChevronDirection::Down,
                        arrowTint, 1.5f);
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<SplitButtonVisual> createSplitButtonVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydaySplitButtonVisual>(host);
}

} // namespace jewel::style
