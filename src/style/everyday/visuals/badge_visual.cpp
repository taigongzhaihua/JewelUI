#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 徽标（设计 10 §7.3）：小圆点 8×8；文字徽标最小高 18、单数字最小宽 18、
// 水平内距 5、圆角为高度一半；默认 Primary / OnPrimary。
constexpr float kSmallSize = 8.0f;
constexpr float kLargeHeight = 18.0f;
constexpr float kLargeMinWidth = 18.0f;
constexpr float kLabelPadding = 5.0f;

class EverydayBadgeVisual final : public BadgeVisual {
public:
    explicit EverydayBadgeVisual(VisualHost& host) : host_(host) {}

    Size measure(const BadgeView& view, Size available) override;
    void paint(PaintContext& context, const BadgeView& view) override;

private:
    TextLayout layoutText(const BadgeView& view, float width) const;
    Brush labelBrush(const BadgeView& view) const;

    VisualHost& host_;
};

Brush EverydayBadgeVisual::labelBrush(const BadgeView& view) const {
    return host_.resolveVisualForeground(view.theme.brush(ColorRole::OnPrimary));
}

TextLayout EverydayBadgeVisual::layoutText(const BadgeView& view, float width) const {
    TextStyle style =
        detail::textStyle(host_, view.theme, TypeScale::LabelSmall, labelBrush(view));
    style.wrapping = TextWrapping::NoWrap;
    style.maxLines = 1;
    style.trimming = TextTrimming::CharacterEllipsis;
    return TextLayout::create(view.text, style, width, view.dpiScale);
}

Size EverydayBadgeVisual::measure(const BadgeView& view, Size available) {
    (void)available;
    if (view.text.empty()) {
        return Size{kSmallSize, kSmallSize};
    }
    const float labelWidth = layoutText(view, 0.0f).width();
    const float width = (std::max)(labelWidth + 2.0f * kLabelPadding, kLargeMinWidth);
    return Size{width, kLargeHeight};
}

void EverydayBadgeVisual::paint(PaintContext& context, const BadgeView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const float radius =
        view.theme.cornerRadius(ShapeScale::Full, (std::min)(bounds.width, bounds.height));
    const Shape container = detail::roundedRect(host_, bounds, radius);
    const Brush background =
        host_.resolveVisualBackground(view.theme.brush(ColorRole::Primary));
    if (!background.isNone()) {
        context.drawShape(container, background);
    }
    if (view.text.empty()) {
        return;
    }
    const float innerWidth = (std::max)(bounds.width - 2.0f * kLabelPadding, 0.0f);
    if (!(innerWidth > 0.0f)) {
        return;
    }
    const TextLayout natural = layoutText(view, 0.0f);
    const float inkWidth = (std::min)(natural.width(), innerWidth);
    const TextLayout label = layoutText(view, innerWidth);
    const Point origin{bounds.x + kLabelPadding + (innerWidth - inkWidth) * 0.5f,
                       bounds.y + (bounds.height - label.height()) * 0.5f};
    context.drawText(label, origin, labelBrush(view));
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<BadgeVisual> createBadgeVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayBadgeVisual>(host);
}

} // namespace jewel::style
