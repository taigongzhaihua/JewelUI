#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <optional>
#include <string_view>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 导航项（设计 10 §6.2.1）：展开形态高 36、左右边距 8、圆角 6，16 DIP
// 图标距选中框左 10，文字距图标 10；收起形态只显示居中的 16 DIP 图标。未选透明，
// 选中使用 PrimaryContainer / OnPrimaryContainer；状态层、水波纹与焦点环随选中框。
constexpr float kMinHeight = 36.0f;
constexpr float kTwoLineHeight = 52.0f;
constexpr float kRowInset = 8.0f;
constexpr float kCompactInset = 4.0f;
constexpr float kContentInset = 10.0f;
constexpr float kIconSize = 16.0f;
constexpr float kTextGap = 10.0f;
constexpr float kTrailingGap = 10.0f;
constexpr float kCompactWidth = 48.0f;
constexpr float kRadius = 6.0f;
constexpr std::int64_t kSelectMs = 120;

class EverydayNavigationItemVisual final : public NavigationItemVisual {
public:
    explicit EverydayNavigationItemVisual(VisualHost& host)
        : host_(host), feedback_(host), selected_(host.createAnimatedValue(0.0f)) {}

    Size measure(const NavigationItemView& view,
                 Size available,
                 std::optional<Size> content) override;
    Shape surface(const NavigationItemView& view) const override;
    void stateChanged(const NavigationItemView& view) override;
    void paint(PaintContext& context, const NavigationItemView& view) override;
    void pressed(const NavigationItemView& view, Point position) override;
    void released(const NavigationItemView& view) override;
    Rect leadingBounds(const NavigationItemView& view) const override;
    Color contentColor(const NavigationItemView& view) const override;

private:
    Rect selectionBox(const NavigationItemView& view) const noexcept;
    float trailingWidth(const NavigationItemView& view) const;
    TextLayout textLayout(const NavigationItemView& view,
                          std::string_view text,
                          TypeScale scale,
                          const Brush& brush,
                          float width) const;
    Color foreground(const NavigationItemView& view, bool strong) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
    anim::AnimatedValue<float> selected_;
    bool selectedState_ = false;
};

Rect EverydayNavigationItemVisual::selectionBox(const NavigationItemView& view) const noexcept {
    const Rect& bounds = view.bounds;
    if (view.compact) {
        const float width =
            (std::max)(bounds.width - 2.0f * kCompactInset, 0.0f);
        return Rect{bounds.x + (bounds.width - width) * 0.5f, bounds.y, width, bounds.height};
    }
    return Rect{bounds.x + kRowInset, bounds.y,
                (std::max)(bounds.width - 2.0f * kRowInset, 0.0f), bounds.height};
}

Color EverydayNavigationItemVisual::foreground(const NavigationItemView& view,
                                               bool strong) const {
    if (!view.enabled) {
        return detail::disabledText(view.theme);
    }
    if (view.selected) {
        return view.theme.color(ColorRole::OnPrimaryContainer);
    }
    return view.theme.color(strong ? ColorRole::OnSurface : ColorRole::OnSurfaceVariant);
}

Color EverydayNavigationItemVisual::contentColor(const NavigationItemView& view) const {
    return foreground(view, false);
}

TextLayout EverydayNavigationItemVisual::textLayout(const NavigationItemView& view,
                                                    std::string_view text,
                                                    TypeScale scale,
                                                    const Brush& brush,
                                                    float width) const {
    TextStyle style = detail::textStyle(host_, view.theme, scale, brush);
    style.wrapping = TextWrapping::NoWrap;
    return TextLayout::create(text, style, width, view.dpiScale);
}

float EverydayNavigationItemVisual::trailingWidth(const NavigationItemView& view) const {
    if (view.compact || view.trailingText.empty()) {
        return 0.0f;
    }
    return textLayout(view, view.trailingText, TypeScale::LabelMedium,
                      SolidBrush{foreground(view, false)}, 0.0f)
        .width();
}

Shape EverydayNavigationItemVisual::surface(const NavigationItemView& view) const {
    return detail::roundedRect(host_, selectionBox(view), kRadius);
}

Rect EverydayNavigationItemVisual::leadingBounds(const NavigationItemView& view) const {
    const Rect box = selectionBox(view);
    if (view.compact) {
        return Rect{box.x + (box.width - kIconSize) * 0.5f,
                    box.y + (box.height - kIconSize) * 0.5f, kIconSize, kIconSize};
    }
    return Rect{box.x + kContentInset, box.y + (box.height - kIconSize) * 0.5f, kIconSize,
                kIconSize};
}

Size EverydayNavigationItemVisual::measure(const NavigationItemView& view,
                                           Size available,
                                           std::optional<Size> content) {
    if (view.compact) {
        const float width = (std::max)(kCompactWidth, content.has_value() ? content->width : 0.0f);
        return Size{width, kMinHeight};
    }
    if (view.customBody) {
        const float bodyWidth = content.has_value() ? content->width : 0.0f;
        const float bodyHeight = content.has_value() ? content->height : 0.0f;
        const float limited =
            std::isfinite(available.width)
                ? (std::min)((std::max)(bodyWidth, 0.0f), (std::max)(available.width, 0.0f))
                : (std::max)(bodyWidth, 0.0f);
        return Size{limited, (std::max)(kMinHeight, bodyHeight)};
    }
    const float start = kRowInset + kContentInset +
                        (view.hasLeading ? kIconSize + kTextGap : 0.0f);
    const float trailing = trailingWidth(view);
    const float end = kRowInset + kContentInset +
                      (trailing > 0.0f ? trailing + kTrailingGap : 0.0f);
    const float insets = start + end;
    const TextLayout headline =
        textLayout(view, view.text, TypeScale::BodyLarge,
                   SolidBrush{foreground(view, true)}, 0.0f);
    float naturalText = headline.width();
    float blockHeight = headline.height();
    if (!view.supportingText.empty()) {
        const TextLayout supporting =
            textLayout(view, view.supportingText, TypeScale::BodySmall,
                       SolidBrush{foreground(view, false)}, 0.0f);
        naturalText = (std::max)(naturalText, supporting.width());
        blockHeight += supporting.height();
    }
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    const float room = bounded > 0.0f ? (std::max)(bounded - insets, 0.0f) : naturalText;
    const float textWidth = (std::min)(naturalText, room);
    const float naturalHeight = view.supportingText.empty() ? kMinHeight : kTwoLineHeight;
    return Size{insets + textWidth,
                (std::max)(naturalHeight, blockHeight + 2.0f * 6.0f)};
}

void EverydayNavigationItemVisual::stateChanged(const NavigationItemView& view) {
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
    if (view.selected != selectedState_) {
        selectedState_ = view.selected;
        host_.animateVisual(anim::tween(selected_, view.selected ? 1.0f : 0.0f,
                                        detail::scaledDuration(view.theme, kSelectMs),
                                        detail::kEaseInOut));
    }
}

void EverydayNavigationItemVisual::pressed(const NavigationItemView& view, Point position) {
    feedback_.pressed(view.theme, position);
}

void EverydayNavigationItemVisual::released(const NavigationItemView& view) {
    feedback_.released(view.theme);
}

void EverydayNavigationItemVisual::paint(PaintContext& context, const NavigationItemView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    if (view.selected != selectedState_) {
        selectedState_ = view.selected;
        selected_.set(view.selected ? 1.0f : 0.0f);
    }
    const Shape shape = surface(view);
    const float selected = std::clamp(selected_.get(), 0.0f, 1.0f);
    if (selected > 0.0f && view.enabled) {
        const Color fill =
            detail::flatOr(theme.brush(ColorRole::PrimaryContainer),
                           theme.color(ColorRole::PrimaryContainer))
                .withAlpha(selected);
        context.drawShape(shape, SolidBrush{fill});
    }
    const detail::FeedbackColors colors =
        view.selected ? detail::selectedFeedback(theme) : detail::neutralFeedback(theme);
    if (view.enabled) {
        feedback_.paintStateLayers(context, theme, shape, colors);
        feedback_.paintRipple(context, theme, shape, selectionBox(view), colors);
        feedback_.paintFocus(context, theme, shape);
    }
    if (view.customBody || view.compact) {
        return;
    }
    const Rect box = selectionBox(view);
    const float textX = box.x + kContentInset +
                        (view.hasLeading ? kIconSize + kTextGap : 0.0f);
    const float trailing = trailingWidth(view);
    const float right =
        box.right() - kContentInset - (trailing > 0.0f ? kTrailingGap + trailing : 0.0f);
    const float textWidth = (std::max)(right - textX, 0.0f);
    if (textWidth > 0.0f) {
        const Brush headlineBrush = SolidBrush{foreground(view, true)};
        const TextLayout headline =
            textLayout(view, view.text, TypeScale::BodyLarge, headlineBrush, textWidth);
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
        const TextLayout trailingLayout = textLayout(
            view, view.trailingText, TypeScale::LabelMedium, trailingBrush, 0.0f);
        context.drawText(trailingLayout,
                         Point{box.right() - kContentInset - trailingLayout.width(),
                               bounds.y + (bounds.height - trailingLayout.height()) * 0.5f},
                         trailingBrush);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<NavigationItemVisual> createNavigationItemVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayNavigationItemVisual>(host);
}

} // namespace jewel::style
