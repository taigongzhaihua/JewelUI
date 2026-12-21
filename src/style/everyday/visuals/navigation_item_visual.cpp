#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>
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
constexpr float kDepthIndent = 16.0f;
constexpr float kChevronSize = 12.0f;
constexpr float kChevronGap = 6.0f;
constexpr float kHeaderHeight = 30.0f;
constexpr float kSeparatorHeight = 9.0f;
constexpr float kSeparatorThickness = 1.0f;
constexpr std::int64_t kSelectMs = 120;
constexpr std::int64_t kExpandMs = 120;

class EverydayNavigationItemVisual final : public NavigationItemVisual {
public:
    explicit EverydayNavigationItemVisual(VisualHost& host)
        : host_(host),
          feedback_(host),
          selected_(host.createAnimatedValue(0.0f)),
          expanded_(host.createAnimatedValue(0.0f)) {}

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
    bool showsChevron(const NavigationItemView& view) const noexcept;
    int levelOf(const NavigationItemView& view) const noexcept;
    TextLayout textLayout(const NavigationItemView& view,
                          std::string_view text,
                          TypeScale scale,
                          const Brush& brush,
                          float width) const;
    Color foreground(const NavigationItemView& view, bool strong) const;
    void paintChevron(PaintContext& context,
                      const NavigationItemView& view,
                      const Rect& box,
                      float progress) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
    anim::AnimatedValue<float> selected_;
    anim::AnimatedValue<float> expanded_;
    bool selectedState_ = false;
    bool expandedState_ = false;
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
    if (view.header) {
        return view.theme.color(ColorRole::OnSurfaceVariant);
    }
    if (view.selected) {
        return view.theme.color(ColorRole::OnPrimaryContainer);
    }
    return view.theme.color(strong ? ColorRole::OnSurface : ColorRole::OnSurfaceVariant);
}

Color EverydayNavigationItemVisual::contentColor(const NavigationItemView& view) const {
    return foreground(view, false);
}

bool EverydayNavigationItemVisual::showsChevron(const NavigationItemView& view) const noexcept {
    return view.expandable && !view.compact && !view.header && !view.separator;
}

int EverydayNavigationItemVisual::levelOf(const NavigationItemView& view) const noexcept {
    return (std::max)(view.level, 0);
}

void EverydayNavigationItemVisual::paintChevron(PaintContext& context,
                                                const NavigationItemView& view,
                                                const Rect& box,
                                                float progress) const {
    if (!(box.width > 0.0f) || !(box.height > 0.0f)) {
        return;
    }
    // 收起指向右，展开顺时针旋转 90° 指向下。
    const float angle = -1.5707963267948966f * (1.0f - std::clamp(progress, 0.0f, 1.0f));
    const float cx = box.x + box.width * 0.5f;
    const float cy = box.y + box.height * 0.5f;
    const float half = kChevronSize * 0.5f;
    const auto rotate = [cx, cy, angle](float dx, float dy) {
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        return Point{cx + dx * c - dy * s, cy + dx * s + dy * c};
    };
    const PathShape chevron{.figures = {PathFigure{
                                 .startPoint = rotate(-half * 0.5f, -half * 0.25f),
                                 .segments = {LineSegment{rotate(0.0f, half * 0.4f)},
                                              LineSegment{rotate(half * 0.5f, -half * 0.25f)}},
                                 .isClosed = false,
                             }}};
    StrokeStyle stroke;
    stroke.width = 1.5f;
    stroke.cap = LineCap::Round;
    stroke.join = LineJoin::Round;
    stroke.brush = SolidBrush{foreground(view, false)};
    context.drawShape(chevron, Brush::none(), stroke);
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
    if (view.compact || view.header || view.separator || view.trailingText.empty()) {
        return 0.0f;
    }
    return textLayout(view, view.trailingText, TypeScale::LabelMedium,
                      SolidBrush{foreground(view, false)}, 0.0f)
        .width();
}

Shape EverydayNavigationItemVisual::surface(const NavigationItemView& view) const {
    if (view.header || view.separator) {
        return Shape{};
    }
    return detail::roundedRect(host_, selectionBox(view), kRadius);
}

Rect EverydayNavigationItemVisual::leadingBounds(const NavigationItemView& view) const {
    const Rect box = selectionBox(view);
    if (view.compact) {
        return Rect{box.x + (box.width - kIconSize) * 0.5f,
                    box.y + (box.height - kIconSize) * 0.5f, kIconSize, kIconSize};
    }
    const float start = box.x + kContentInset + static_cast<float>(levelOf(view)) * kDepthIndent;
    return Rect{start, box.y + (box.height - kIconSize) * 0.5f, kIconSize, kIconSize};
}

Size EverydayNavigationItemVisual::measure(const NavigationItemView& view,
                                           Size available,
                                           std::optional<Size> content) {
    if (view.separator) {
        return Size{0.0f, kSeparatorHeight};
    }
    const float levelIndent = static_cast<float>(levelOf(view)) * kDepthIndent;
    if (view.header) {
        const TextLayout header =
            textLayout(view, view.text, TypeScale::LabelMedium,
                       SolidBrush{foreground(view, false)}, 0.0f);
        const float start = kRowInset + kContentInset + levelIndent;
        const float end = kRowInset + kContentInset;
        const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
        const float room =
            bounded > 0.0f ? (std::max)(bounded - start - end, 0.0f) : header.width();
        return Size{start + (std::min)(header.width(), room) + end, kHeaderHeight};
    }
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
    const float chevron = showsChevron(view) ? kChevronSize + kChevronGap : 0.0f;
    const float start = kRowInset + kContentInset + levelIndent +
                        (view.hasLeading ? kIconSize + kTextGap : 0.0f);
    const float trailing = trailingWidth(view);
    const float end = kRowInset + kContentInset + chevron +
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
    if (view.header || view.separator) {
        feedback_.stateChanged(view.theme, false, false, false, false);
        return;
    }
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
    if (view.selected != selectedState_) {
        selectedState_ = view.selected;
        host_.animateVisual(anim::tween(selected_, view.selected ? 1.0f : 0.0f,
                                        detail::scaledDuration(view.theme, kSelectMs),
                                        detail::kEaseInOut));
    }
    if (view.expanded != expandedState_) {
        expandedState_ = view.expanded;
        host_.animateVisual(anim::tween(expanded_, view.expanded ? 1.0f : 0.0f,
                                        detail::scaledDuration(view.theme, kExpandMs),
                                        detail::kEaseInOut));
    }
}

void EverydayNavigationItemVisual::pressed(const NavigationItemView& view, Point position) {
    if (view.header || view.separator) {
        return;
    }
    feedback_.pressed(view.theme, position);
}

void EverydayNavigationItemVisual::released(const NavigationItemView& view) {
    if (view.header || view.separator) {
        return;
    }
    feedback_.released(view.theme);
}

void EverydayNavigationItemVisual::paint(PaintContext& context, const NavigationItemView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    if (view.separator) {
        const float x = bounds.x + kRowInset;
        const float width = (std::max)(bounds.width - 2.0f * kRowInset, 0.0f);
        if (width > 0.0f) {
            const float y = bounds.y + (bounds.height - kSeparatorThickness) * 0.5f;
            const Shape line =
                detail::roundedRect(host_, Rect{x, y, width, kSeparatorThickness}, 0.0f);
            context.drawShape(line, SolidBrush{theme.color(ColorRole::OutlineVariant)});
        }
        return;
    }
    if (view.header) {
        const Rect box = selectionBox(view);
        const float textX = box.x + kContentInset +
                            static_cast<float>(levelOf(view)) * kDepthIndent;
        const float right = box.right() - kContentInset;
        const float textWidth = (std::max)(right - textX, 0.0f);
        if (textWidth > 0.0f && !view.text.empty()) {
            const Brush brush = SolidBrush{foreground(view, false)};
            const TextLayout layout =
                textLayout(view, view.text, TypeScale::LabelMedium, brush, textWidth);
            context.drawText(layout,
                             Point{textX, bounds.y + (bounds.height - layout.height()) * 0.5f},
                             brush);
        }
        return;
    }
    if (view.selected != selectedState_) {
        selectedState_ = view.selected;
        selected_.set(view.selected ? 1.0f : 0.0f);
    }
    if (view.expanded != expandedState_) {
        expandedState_ = view.expanded;
        expanded_.set(view.expanded ? 1.0f : 0.0f);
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
    const float levelIndent = static_cast<float>(levelOf(view)) * kDepthIndent;
    const float textX = box.x + kContentInset + levelIndent +
                        (view.hasLeading ? kIconSize + kTextGap : 0.0f);
    float right = box.right() - kContentInset;
    if (showsChevron(view)) {
        const Rect chevronBox{right - kChevronSize,
                              bounds.y + (bounds.height - kChevronSize) * 0.5f,
                              kChevronSize, kChevronSize};
        paintChevron(context, view, chevronBox, expanded_.get());
        right -= kChevronSize + kChevronGap;
    }
    const float trailing = trailingWidth(view);
    float trailingX = 0.0f;
    if (trailing > 0.0f) {
        right -= trailing;
        trailingX = right;
        right -= kTrailingGap;
    }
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
    if (trailing > 0.0f) {
        const Brush trailingBrush = SolidBrush{foreground(view, false)};
        const TextLayout trailingLayout = textLayout(
            view, view.trailingText, TypeScale::LabelMedium, trailingBrush, 0.0f);
        context.drawText(trailingLayout,
                         Point{trailingX,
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
