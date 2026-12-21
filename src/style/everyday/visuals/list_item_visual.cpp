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

// Everyday 列表项（设计 10 §6.1）：`standard`（空、单行最小 36、双行最小 56、水平内距
// 12、圆角 6）、`compact`（28、8、4）、`navigation`（36、10、6）、`card`（独立表面和
// 边框）。Rest 透明，hover/pressed 中性状态层，selected 用 PrimaryContainer /
// OnPrimaryContainer；颜色变化 120ms。
constexpr float kStandardInset = 12.0f;
constexpr float kCompactInset = 8.0f;
constexpr float kNavigationInset = 10.0f;
constexpr float kVerticalInset = 6.0f;
constexpr float kLeadingSize = 20.0f;
constexpr float kTextGap = 8.0f;
constexpr float kCheckSize = 14.0f;
constexpr float kCheckWidth = 2.0f;
constexpr std::int64_t kSelectMs = 120;

enum class ItemStyle : int {
    Standard = 0,
    Compact = 1,
    Navigation = 2,
    Card = 3,
};

ItemStyle styleOf(const ListItemView& view) noexcept {
    if (view.variant == "compact") {
        return ItemStyle::Compact;
    }
    if (view.variant == "navigation" || view.variant == "navigation-compact") {
        return ItemStyle::Navigation;
    }
    if (view.variant == "card") {
        return ItemStyle::Card;
    }
    return ItemStyle::Standard;
}

float rowRadius(const ListItemView& view) noexcept {
    switch (styleOf(view)) {
    case ItemStyle::Compact:
        return 4.0f;
    case ItemStyle::Navigation:
    case ItemStyle::Standard:
    case ItemStyle::Card:
        break;
    }
    return 6.0f;
}

float horizontalInset(const ListItemView& view) noexcept {
    switch (styleOf(view)) {
    case ItemStyle::Compact:
        return kCompactInset;
    case ItemStyle::Navigation:
        return kNavigationInset;
    case ItemStyle::Standard:
    case ItemStyle::Card:
        break;
    }
    return kStandardInset;
}

class EverydayListItemVisual final : public ListItemVisual {
public:
    explicit EverydayListItemVisual(VisualHost& host)
        : host_(host), feedback_(host), selected_(host.createAnimatedValue(0.0f)) {}

    Size measure(const ListItemView& view,
                 Size available,
                 std::optional<Size> content) override;
    Shape surface(const ListItemView& view) const override;
    void stateChanged(const ListItemView& view) override;
    void paint(PaintContext& context, const ListItemView& view) override;
    void pressed(const ListItemView& view, Point position) override;
    void released(const ListItemView& view) override;
    Rect leadingBounds(const ListItemView& view) const override;
    Color contentColor(const ListItemView& view) const override;

private:
    float leadingSlot(const ListItemView& view) const noexcept;
    float textStart(const ListItemView& view, const Rect& box) const noexcept;
    float trailingWidth(const ListItemView& view) const;
    TextLayout textLayout(const ListItemView& view,
                          std::string_view text,
                          TypeScale scale,
                          const Brush& brush,
                          float width) const;
    Color foreground(const ListItemView& view, bool strong) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
    anim::AnimatedValue<float> selected_;
    bool selectedState_ = false;
};

float EverydayListItemVisual::leadingSlot(const ListItemView& view) const noexcept {
    return (std::max)(kLeadingSize, view.hasLeading
                                        ? (std::max)(view.leadingSize.width,
                                                     view.leadingSize.height)
                                        : 0.0f);
}

float EverydayListItemVisual::textStart(const ListItemView& view, const Rect& box) const noexcept {
    const float inset = horizontalInset(view);
    if (styleOf(view) == ItemStyle::Navigation && view.bounds.width <= 64.0f) {
        return 0.0f;
    }
    return box.x + inset + (view.hasLeading ? leadingSlot(view) + kTextGap : 0.0f);
}

Color EverydayListItemVisual::foreground(const ListItemView& view, bool strong) const {
    if (!view.enabled) {
        return detail::disabledText(view.theme);
    }
    if (view.selected) {
        return view.theme.color(ColorRole::OnPrimaryContainer);
    }
    return view.theme.color(strong ? ColorRole::OnSurface : ColorRole::OnSurfaceVariant);
}

Color EverydayListItemVisual::contentColor(const ListItemView& view) const {
    return foreground(view, false);
}

TextLayout EverydayListItemVisual::textLayout(const ListItemView& view,
                                              std::string_view text,
                                              TypeScale scale,
                                              const Brush& brush,
                                              float width) const {
    TextStyle style = detail::textStyle(host_, view.theme, scale, brush);
    style.wrapping = TextWrapping::NoWrap;
    return TextLayout::create(text, style, width, view.dpiScale);
}

float EverydayListItemVisual::trailingWidth(const ListItemView& view) const {
    if (view.trailingText.empty()) {
        return 0.0f;
    }
    return textLayout(view, view.trailingText, TypeScale::LabelMedium,
                      SolidBrush{foreground(view, false)}, 0.0f)
        .width();
}

Shape EverydayListItemVisual::surface(const ListItemView& view) const {
    return detail::roundedRect(host_, view.theme, view.bounds, rowRadius(view));
}

Rect EverydayListItemVisual::leadingBounds(const ListItemView& view) const {
    const Rect& bounds = view.bounds;
    const float size = leadingSlot(view);
    if (styleOf(view) == ItemStyle::Navigation && bounds.width <= 64.0f) {
        return Rect{bounds.x + (bounds.width - size) * 0.5f,
                    bounds.y + (bounds.height - size) * 0.5f, size, size};
    }
    return Rect{bounds.x + horizontalInset(view), bounds.y + (bounds.height - size) * 0.5f,
                size, size};
}

Size EverydayListItemVisual::measure(const ListItemView& view,
                                     Size available,
                                     std::optional<Size> content) {
    const bool compact = styleOf(view) == ItemStyle::Compact;
    const float oneLine = compact ? 28.0f : 36.0f;
    const float twoLine = view.supportingText.empty() ? oneLine : (compact ? 44.0f : 56.0f);
    if (view.customBody) {
        const float bodyWidth = content.has_value() ? content->width : 0.0f;
        const float bodyHeight = content.has_value() ? content->height : 0.0f;
        const float limited =
            std::isfinite(available.width)
                ? (std::min)((std::max)(bodyWidth, 0.0f), (std::max)(available.width, 0.0f))
                : (std::max)(bodyWidth, 0.0f);
        return Size{limited, (std::max)(oneLine, bodyHeight)};
    }
    const float textRight = horizontalInset(view) + (trailingWidth(view) > 0.0f
                                                         ? kTextGap + trailingWidth(view)
                                                         : 0.0f);
    const float insets = horizontalInset(view) + textRight;
    const TextLayout headline =
        textLayout(view, view.text, compact ? TypeScale::BodyMedium : TypeScale::BodyLarge,
                   SolidBrush{foreground(view, true)}, 0.0f);
    float naturalText = headline.width();
    float blockHeight = headline.height();
    if (!view.supportingText.empty()) {
        const TextLayout supporting = textLayout(view, view.supportingText, TypeScale::BodySmall,
                                                 SolidBrush{foreground(view, false)}, 0.0f);
        naturalText = (std::max)(naturalText, supporting.width());
        blockHeight += supporting.height();
    }
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    const float room = bounded > 0.0f ? (std::max)(bounded - insets, 0.0f) : naturalText;
    const float textWidth = (std::min)(naturalText, room);
    float height = (std::max)(twoLine, blockHeight + 2.0f * kVerticalInset);
    if (content.has_value()) {
        height = (std::max)(height, content->height + 2.0f * kVerticalInset);
    }
    return Size{insets + textWidth, height};
}

void EverydayListItemVisual::stateChanged(const ListItemView& view) {
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
    if (view.selected != selectedState_) {
        selectedState_ = view.selected;
        host_.animateVisual(anim::tween(selected_, view.selected ? 1.0f : 0.0f,
                                        detail::scaledDuration(view.theme, kSelectMs),
                                        detail::kEaseInOut));
    }
}

void EverydayListItemVisual::pressed(const ListItemView& view, Point position) {
    feedback_.pressed(view.theme, position);
}

void EverydayListItemVisual::released(const ListItemView& view) {
    feedback_.released(view.theme);
}

void EverydayListItemVisual::paint(PaintContext& context, const ListItemView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    if (view.selected != selectedState_) {
        // 导航项等分离构造的条目不会收到属性的 stateChanged；绘制时补齐当前选中态。
        selectedState_ = view.selected;
        selected_.set(view.selected ? 1.0f : 0.0f);
    }
    const Shape shape = surface(view);
    const float selected = std::clamp(selected_.get(), 0.0f, 1.0f);
    if (selected > 0.0f && view.enabled) {
        const Color fill = detail::flatOr(theme.brush(ColorRole::PrimaryContainer),
                                          theme.color(ColorRole::PrimaryContainer))
                               .withAlpha(selected);
        context.drawShape(shape, SolidBrush{fill});
    }
    const detail::FeedbackColors colors =
        view.selected ? detail::selectedFeedback(theme) : detail::neutralFeedback(theme);
    if (view.enabled) {
        feedback_.paintStateLayers(context, theme, shape, colors);
        feedback_.paintRipple(context, theme, shape, bounds, colors);
    }
    if (view.enabled) {
        feedback_.paintFocus(context, theme, shape);
    }
    if (view.customBody) {
        return;
    }
    const bool compact = styleOf(view) == ItemStyle::Compact;
    if (styleOf(view) == ItemStyle::Navigation && bounds.width <= 64.0f) {
        const Rect iconBox = leadingBounds(view);
        if (view.hasLeading) {
            (void)iconBox;
        }
        return;
    }
    const float textX = textStart(view, bounds);
    const float trailing = trailingWidth(view);
    const float right =
        bounds.right() - horizontalInset(view) - (trailing > 0.0f ? kTextGap + trailing : 0.0f);
    const float textWidth = (std::max)(right - textX, 0.0f);
    if (textWidth > 0.0f) {
        const TypeScale headlineScale = compact ? TypeScale::BodyMedium : TypeScale::BodyLarge;
        const Brush headlineBrush = SolidBrush{foreground(view, true)};
        const TextLayout headline =
            textLayout(view, view.text, headlineScale, headlineBrush, textWidth);
        std::optional<TextLayout> supporting;
        float blockHeight = headline.height();
        const Brush supportingBrush = SolidBrush{foreground(view, false)};
        if (!view.supportingText.empty()) {
            supporting = textLayout(view, view.supportingText, TypeScale::BodySmall,
                                    supportingBrush, textWidth);
            blockHeight += supporting->height();
        }
        const float blockY = bounds.y + (bounds.height - blockHeight) * 0.5f;
        context.drawText(headline, Point{textX, blockY}, headlineBrush);
        if (supporting.has_value()) {
            context.drawText(*supporting, Point{textX, blockY + headline.height()},
                             supportingBrush);
        }
    }
    if (!view.trailingText.empty()) {
        const Brush trailingBrush = SolidBrush{foreground(view, false)};
        const TextLayout trailingLayout = textLayout(view, view.trailingText,
                                                     TypeScale::LabelMedium, trailingBrush, 0.0f);
        context.drawText(trailingLayout,
                         Point{bounds.right() - horizontalInset(view) - trailingLayout.width(),
                               bounds.y + (bounds.height - trailingLayout.height()) * 0.5f},
                         trailingBrush);
    }
    if (view.selected && view.enabled && selected > 0.0f) {
        // 多选/选中项的勾选标记画在行尾内侧，避免只靠颜色表达选择。
        const float checkX = bounds.right() - horizontalInset(view) - kCheckSize -
                             (trailing > 0.0f ? trailing + kTextGap : 0.0f);
        const float checkY = bounds.y + (bounds.height - kCheckSize) * 0.5f;
        StrokeStyle stroke;
        stroke.width = kCheckWidth;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = SolidBrush{theme.color(ColorRole::OnPrimaryContainer)
                                      .withAlpha(selected)};
        context.drawShape(detail::checkMarkPath(Point{checkX, checkY}, kCheckSize),
                          Brush::none(), stroke);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<ListItemVisual> createListItemVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayListItemVisual>(host);
}

} // namespace jewel::style
