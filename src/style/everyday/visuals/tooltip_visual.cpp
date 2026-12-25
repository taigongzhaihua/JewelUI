#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 提示条（设计 10 §7.3）：InverseSurface / InverseOnSurface、圆角 6、
// 内距 10×6、字号 12（BodySmall）、Tooltip 阴影（Level2）。
constexpr float kPaddingX = 10.0f;
constexpr float kPaddingY = 6.0f;
constexpr float kMaxCharacters = 60.0f;

class EverydayTooltipVisual final : public TooltipVisual {
public:
    explicit EverydayTooltipVisual(VisualHost& host) : host_(host) {}

    float shadowBleed() const override;
    Size measure(const TooltipView& view, Size available) override;
    void paint(PaintContext& context, const TooltipView& view) override;

private:
    float bleedFor(const Theme& theme) const;
    Rect cardBounds(const TooltipView& view) const;
    float wrapWidth(const TooltipView& view) const;
    float textWidth(const TooltipView& view) const;
    TextLayout labelLayout(const TooltipView& view, float width) const;

    VisualHost& host_;
};

float EverydayTooltipVisual::bleedFor(const Theme& theme) const {
    return detail::shadowBleed(theme, ElevationLevel::Level2);
}

float EverydayTooltipVisual::shadowBleed() const {
    // 没有主题时按标准方案：Level2 的模糊 22 + 偏移 5。
    return 27.0f;
}

Rect EverydayTooltipVisual::cardBounds(const TooltipView& view) const {
    const float bleed = bleedFor(view.theme);
    return Rect{view.bounds.x + bleed,
                view.bounds.y + bleed,
                (std::max)(view.bounds.width - 2.0f * bleed, 0.0f),
                (std::max)(view.bounds.height - 2.0f * bleed, 0.0f)};
}

float EverydayTooltipVisual::wrapWidth(const TooltipView& view) const {
    return kMaxCharacters * view.theme.typography(TypeScale::BodySmall).font.size();
}

float EverydayTooltipVisual::textWidth(const TooltipView& view) const {
    const Rect card = cardBounds(view);
    const float room = (std::min)(card.width - 2.0f * kPaddingX, wrapWidth(view));
    return (std::max)(room, 1.0f);
}

TextLayout EverydayTooltipVisual::labelLayout(const TooltipView& view, float width) const {
    TextStyle style = detail::textStyle(
        host_, view.theme, TypeScale::BodySmall,
        host_.resolveVisualForeground(view.theme.brush(ColorRole::InverseOnSurface)));
    style.wrapping = TextWrapping::Wrap;
    return TextLayout::create(view.text, style, width, view.dpiScale);
}

Size EverydayTooltipVisual::measure(const TooltipView& view, Size available) {
    const float cap = wrapWidth(view);
    const float bleed = bleedFor(view.theme);
    float limit = 0.0f;
    if (std::isfinite(available.width)) {
        const float room = available.width - 2.0f * (bleed + kPaddingX);
        limit = (std::max)(room, 1.0f);
    }
    TextLayout label = labelLayout(view, limit);
    if (label.width() > cap) {
        label = labelLayout(view, cap);
    }
    Size desired{label.width() + 2.0f * (kPaddingX + bleed),
                 label.height() + 2.0f * (kPaddingY + bleed)};
    if (std::isfinite(available.height)) {
        desired.height = (std::min)(desired.height, available.height);
    }
    return desired;
}

void EverydayTooltipVisual::paint(PaintContext& context, const TooltipView& view) {
    const Rect card = cardBounds(view);
    if (!(card.width > 0.0f) || !(card.height > 0.0f)) {
        return;
    }
    const Shape surface = detail::roundedRect(host_, view.theme, card, ShapeScale::Small);
    detail::paintElevatedShadow(context, host_, view.theme, surface, ElevationLevel::Level2);
    detail::paintFloatingSurface(context, host_, view.theme, surface, ColorRole::InverseSurface,
                                 0.95f, 0.94f);
    if (detail::isHighContrast(view.theme)) {
        context.drawBorder(surface, detail::uniformBorder(view.theme.color(ColorRole::Outline)));
    } else {
        const Color rim =
            detail::mixColor(view.theme.color(ColorRole::InverseOnSurface),
                             view.theme.color(ColorRole::InverseSurface), 0.72f);
        context.drawBorder(surface, detail::uniformBorder(rim, detail::kStroke));
    }
    const TextLayout label = labelLayout(view, textWidth(view));
    const Point origin{card.x + kPaddingX, card.y + (card.height - label.height()) * 0.5f};
    context.drawText(label, origin,
                     host_.resolveVisualForeground(view.theme.brush(ColorRole::InverseOnSurface)));
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<TooltipVisual> createTooltipVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayTooltipVisual>(host);
}

} // namespace jewel::style
