#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 数字输入框步进列（设计 10 §5.1）：约宽 28、单条分隔线、箭头 14；
// 到边界时仅相应方向按钮禁用由控件表达（通过 hoveredSpin/pressedSpin）。
constexpr float kSpinWidth = 28.0f;
constexpr float kMinHeight = 32.0f;

struct BoxRects {
    Rect field;
    Rect column;
};

BoxRects boxRects(const NumberBoxView& view) {
    const Rect& bounds = view.bounds;
    const float width = (std::max)(bounds.width, 0.0f);
    const float spinWidth = (std::min)(kSpinWidth, width);
    const float fieldWidth = (std::max)(width - spinWidth, 0.0f);
    return BoxRects{
        Rect{bounds.x, bounds.y, fieldWidth, bounds.height},
        Rect{bounds.x + fieldWidth, bounds.y, spinWidth, bounds.height},
    };
}

class EverydayNumberBoxVisual final : public NumberBoxVisual {
public:
    explicit EverydayNumberBoxVisual(VisualHost& host)
        : host_(host),
          upHover_(host.createAnimatedValue(0.0f)),
          upPress_(host.createAnimatedValue(0.0f)),
          downHover_(host.createAnimatedValue(0.0f)),
          downPress_(host.createAnimatedValue(0.0f)) {}

    float trailingInset(const NumberBoxView& view) const override;
    Size measure(const NumberBoxView& view, Size available, Size field) override;
    Rect fieldBounds(const NumberBoxView& view) const override;
    int spinAt(const NumberBoxView& view, Point position) const override;
    void stateChanged(const NumberBoxView& view) override;
    void paint(PaintContext& context, const NumberBoxView& view) override;

private:
    void animateHalf(const NumberBoxView& view,
                     anim::AnimatedValue<float>& hover,
                     anim::AnimatedValue<float>& press,
                     bool& hoveredState,
                     bool& pressedState,
                     bool hovered,
                     bool pressed);
    Color iconColor(const NumberBoxView& view) const;

    VisualHost& host_;
    anim::AnimatedValue<float> upHover_;
    anim::AnimatedValue<float> upPress_;
    anim::AnimatedValue<float> downHover_;
    anim::AnimatedValue<float> downPress_;
    bool upHovered_ = false;
    bool upPressed_ = false;
    bool downHovered_ = false;
    bool downPressed_ = false;
};

float EverydayNumberBoxVisual::trailingInset(const NumberBoxView& view) const {
    (void)view;
    return kSpinWidth;
}

Size EverydayNumberBoxVisual::measure(const NumberBoxView& view, Size available, Size field) {
    const float width = field.width + trailingInset(view);
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    const float clampedWidth = bounded > 0.0f ? (std::min)(width, bounded) : width;
    return Size{clampedWidth, (std::max)(field.height, kMinHeight)};
}

Rect EverydayNumberBoxVisual::fieldBounds(const NumberBoxView& view) const {
    return boxRects(view).field;
}

int EverydayNumberBoxVisual::spinAt(const NumberBoxView& view, Point position) const {
    const Rect column = boxRects(view).column;
    if (column.width <= 0.0f || column.height <= 0.0f || !column.contains(position)) {
        return NumberBoxView::kNoSpin;
    }
    const float middle = column.y + column.height * 0.5f;
    return position.y < middle ? NumberBoxView::kUpSpin : NumberBoxView::kDownSpin;
}

void EverydayNumberBoxVisual::animateHalf(const NumberBoxView& view,
                                          anim::AnimatedValue<float>& hover,
                                          anim::AnimatedValue<float>& press,
                                          bool& hoveredState,
                                          bool& pressedState,
                                          bool hovered,
                                          bool pressed) {
    if (hovered == hoveredState && pressed == pressedState) {
        return;
    }
    const bool wasHovered = hoveredState;
    hoveredState = hovered;
    pressedState = pressed;
    if (hovered != wasHovered) {
        const std::int64_t ms = hovered ? 140 : 180;
        const anim::Duration duration = detail::scaledDuration(view.theme, ms);
        host_.animateVisual(anim::tween(hover, hovered ? 1.0f : 0.0f, duration,
                                        hovered ? detail::kEaseOut : detail::kEaseInOutSine));
    }
    const std::int64_t ms = pressed ? 70 : 220;
    const anim::Duration duration = detail::scaledDuration(view.theme, ms);
    host_.animateVisual(anim::tween(press, pressed ? 1.0f : 0.0f, duration,
                                    pressed ? detail::kEaseOut : detail::kSpringSoft));
}

void EverydayNumberBoxVisual::stateChanged(const NumberBoxView& view) {
    const bool enabled = view.enabled;
    animateHalf(view, upHover_, upPress_, upHovered_, upPressed_,
                enabled && view.hoveredSpin == NumberBoxView::kUpSpin,
                enabled && view.pressedSpin == NumberBoxView::kUpSpin);
    animateHalf(view, downHover_, downPress_, downHovered_, downPressed_,
                enabled && view.hoveredSpin == NumberBoxView::kDownSpin,
                enabled && view.pressedSpin == NumberBoxView::kDownSpin);
}

Color EverydayNumberBoxVisual::iconColor(const NumberBoxView& view) const {
    if (!view.enabled) {
        return detail::disabledText(view.theme);
    }
    return view.theme.color(ColorRole::OnSurfaceVariant);
}

void EverydayNumberBoxVisual::paint(PaintContext& context, const NumberBoxView& view) {
    const Rect column = boxRects(view).column;
    if (!(column.width > 0.0f) || !(column.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    const Color tint = iconColor(view);
    const Color hoverTint = theme.color(ColorRole::OnSurfaceVariant);
    const float hoverAlpha =
        detail::isDark(theme) ? detail::kHoverAlphaDark : detail::kHoverAlphaLight;
    const float pressAlpha =
        detail::isDark(theme) ? detail::kPressAlphaDark : detail::kPressAlphaLight;
    const auto drawLayer = [&](const Rect& half, float hover, float press) {
        hover = std::clamp(hover, 0.0f, 1.0f);
        press = std::clamp(press, 0.0f, 1.0f);
        if (!(hover > 0.0f) && !(press > 0.0f)) {
            return;
        }
        const float alpha = hoverAlpha * hover + pressAlpha * press;
        if (alpha > 0.0f) {
            context.drawShape(
                detail::roundedRect(host_, half, theme.cornerRadius(ShapeScale::ExtraSmall)),
                SolidBrush{hoverTint.withAlpha(alpha)});
        }
    };
    const Rect topHalf{column.x, column.y, column.width, column.height * 0.5f};
    const Rect bottomHalf{column.x, column.y + column.height * 0.5f, column.width,
                          column.height * 0.5f};
    drawLayer(topHalf, upHover_.get(), upPress_.get());
    drawLayer(bottomHalf, downHover_.get(), downPress_.get());

    // 单条分隔线：左侧画在步进列内缘，与文本框分界。
    const Color line = view.enabled ? theme.color(ColorRole::OutlineVariant)
                                    : detail::disabledBorder(theme);
    context.drawShape(
        rectShape(Rect{column.x, column.y + 5.0f, detail::kStroke,
                       (std::max)(column.height - 10.0f, 0.0f)},
                  CornerRadii{}, CornerSmoothing{}),
        SolidBrush{line});

    const float iconSize = 12.0f;
    const float iconX = column.x + column.width * 0.5f - iconSize * 0.5f;
    const auto arrowTint = [&](float hover, float press) {
        if (!view.enabled || detail::isHighContrast(theme)) {
            return tint;
        }
        const float active = std::max(std::clamp(hover, 0.0f, 1.0f), std::clamp(press, 0.0f, 1.0f));
        return detail::mixColor(tint, theme.color(ColorRole::Primary), active * 0.85f);
    };
    detail::drawChevron(context,
                        Rect{iconX, column.y + column.height * 0.25f - iconSize * 0.5f,
                             iconSize, iconSize},
                        iconSize * 0.5f, detail::ChevronDirection::Up,
                        arrowTint(upHover_.get(), upPress_.get()), 1.5f);
    detail::drawChevron(context,
                        Rect{iconX, column.y + column.height * 0.75f - iconSize * 0.5f,
                             iconSize, iconSize},
                        iconSize * 0.5f, detail::ChevronDirection::Down,
                        arrowTint(downHover_.get(), downPress_.get()), 1.5f);
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<NumberBoxVisual> createNumberBoxVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayNumberBoxVisual>(host);
}

} // namespace jewel::style
