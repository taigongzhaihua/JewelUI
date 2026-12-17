#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <optional>
#include <string_view>

namespace jewel::style::md3 {
namespace {

// MD3 Badge（md.comp.badge）：小徽标 6×6、圆角 3；大徽标高 16、最小宽 16、最大宽 34、
// 文字左右各 4 DIP、LabelSmall，圆角 8（Full 取短边一半）。
constexpr float kSmallSize = 6.0f;
constexpr float kLargeHeight = 16.0f;
constexpr float kLargeMinWidth = 16.0f;
constexpr float kLargeMaxWidth = 34.0f;
constexpr float kLabelPadding = 4.0f;

class Md3BadgeVisual final : public BadgeVisual {
public:
    explicit Md3BadgeVisual(VisualHost& host) : host_(host) {}

    Size measure(const BadgeView& view, Size available) override;
    void paint(PaintContext& context, const BadgeView& view) override;

private:
    TextLayout layoutText(const BadgeView& view, float width) const;
    Brush labelBrush(const BadgeView& view) const;

    VisualHost& host_;
};

TextLayout Md3BadgeVisual::layoutText(const BadgeView& view, float width) const {
    const TypeStyle& type = view.theme.typography(TypeScale::LabelSmall);
    TextStyle style;
    style.font = host_.resolveVisualFont(type.font);
    style.lineHeight = type.lineHeight;
    style.letterSpacing = type.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.maxLines = 1;
    style.trimming = TextTrimming::CharacterEllipsis;
    style.foreground = labelBrush(view);
    return TextLayout::create(view.text, style, width, view.dpiScale);
}

Brush Md3BadgeVisual::labelBrush(const BadgeView& view) const {
    return host_.resolveVisualForeground(view.theme.brush(ColorRole::OnError));
}

Size Md3BadgeVisual::measure(const BadgeView& view, Size available) {
    (void)available;
    if (view.text.empty()) {
        return Size{kSmallSize, kSmallSize};
    }
    const float labelWidth = layoutText(view, 0.0f).width();
    const float width = std::clamp(labelWidth + 2.0f * kLabelPadding, kLargeMinWidth,
                                   kLargeMaxWidth);
    return Size{width, kLargeHeight};
}

void Md3BadgeVisual::paint(PaintContext& context, const BadgeView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const float radius =
        view.theme.cornerRadius(ShapeScale::Full, (std::min)(bounds.width, bounds.height));
    const Shape container =
        rectShape(bounds, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                  host_.resolveVisualSmoothing(CornerSmoothing{}));
    const Brush background =
        host_.resolveVisualBackground(view.theme.brush(ColorRole::Error));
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

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<BadgeVisual> createBadgeVisual(VisualHost& host) {
    return std::make_unique<md3::Md3BadgeVisual>(host);
}

} // namespace jewel::style
