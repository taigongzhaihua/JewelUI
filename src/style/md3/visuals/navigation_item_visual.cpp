#include <jewel/style/control_visual.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string_view>

#include "interaction_feedback.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 导航项几何保持导航抽屉/导航栏的既有规格：行高 56 / 72，选中指示器左右内缩
// 12 DIP 的整高药丸，内容左右 16 DIP、前置 24 DIP 图标与文字距 12；收起窄栏只画
// 居中 24 DIP 图标与 32 高的小药丸。层级每深一级缩进 16 DIP。
constexpr float kNavIndicatorInset = 12.0f;
constexpr float kNavContentInset = 16.0f;
constexpr float kNavIconGap = 12.0f;
constexpr float kNavCompactWidth = 48.0f;
constexpr float kNavCompactIndicatorInset = 4.0f;
constexpr float kNavCompactIndicatorHeight = 32.0f;
constexpr float kNavCompactIndicatorMaxWidth = 56.0f;
constexpr float kLeadingSize = 24.0f;
constexpr float kOneLineHeight = 56.0f;
constexpr float kTwoLineHeight = 72.0f;
constexpr float kVerticalInset = 8.0f;
constexpr float kDisabledContentAlpha = 0.38f;
constexpr float kDepthIndent = 16.0f;
constexpr float kChevronSize = 12.0f;
constexpr float kChevronGap = 6.0f;
constexpr float kHeaderHeight = 40.0f;
constexpr float kSeparatorHeight = 9.0f;
constexpr float kSeparatorThickness = 1.0f;

constexpr TypeScale kHeadlineScale = TypeScale::BodyLarge;
constexpr TypeScale kSupportingScale = TypeScale::BodyMedium;
constexpr TypeScale kTrailingScale = TypeScale::BodySmall;

class Md3NavigationItemVisual final : public NavigationItemVisual {
public:
    explicit Md3NavigationItemVisual(VisualHost& host)
        : host_(host), feedback_(host), expanded_(host.createAnimatedValue(0.0f)) {}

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
    int levelOf(const NavigationItemView& view) const noexcept;
    Rect workBounds(const NavigationItemView& view) const noexcept;
    Rect indicatorBox(const NavigationItemView& view) const noexcept;
    bool showsChevron(const NavigationItemView& view) const noexcept;
    float leadingSlotWidth(const NavigationItemView& view) const noexcept;
    float trailingWidth(const NavigationItemView& view) const;
    Brush resolvedBackground(const NavigationItemView& view) const;
    Brush resolvedText(const NavigationItemView& view, ColorRole role) const;
    Color stateLayerColor(const NavigationItemView& view) const;
    TextLayout textLayout(const NavigationItemView& view,
                          std::string_view text,
                          TypeScale scale,
                          const Brush& brush,
                          float width) const;
    void paintChevron(PaintContext& context,
                      const NavigationItemView& view,
                      const Rect& box,
                      float progress) const;

    VisualHost& host_;
    InteractionFeedback feedback_;
    anim::AnimatedValue<float> expanded_;
    bool expandedState_ = false;
};

int Md3NavigationItemVisual::levelOf(const NavigationItemView& view) const noexcept {
    return (std::max)(view.level, 0);
}

Rect Md3NavigationItemVisual::workBounds(const NavigationItemView& view) const noexcept {
    Rect bounds = view.bounds;
    if (!view.compact && !view.header && !view.separator) {
        const float indent = static_cast<float>(levelOf(view)) * kDepthIndent;
        bounds.x += indent;
        bounds.width = (std::max)(bounds.width - indent, 0.0f);
    }
    return bounds;
}

Rect Md3NavigationItemVisual::indicatorBox(const NavigationItemView& view) const noexcept {
    const Rect bounds = workBounds(view);
    if (view.compact) {
        const float width = (std::min)(
            kNavCompactIndicatorMaxWidth,
            (std::max)(bounds.width - 2.0f * kNavCompactIndicatorInset, 0.0f));
        const float height = (std::min)(kNavCompactIndicatorHeight,
                                        (std::max)(bounds.height, 0.0f));
        return Rect{bounds.x + (bounds.width - width) * 0.5f,
                    bounds.y + (bounds.height - height) * 0.5f, width, height};
    }
    return Rect{bounds.x + kNavIndicatorInset, bounds.y,
                (std::max)(bounds.width - 2.0f * kNavIndicatorInset, 0.0f), bounds.height};
}

bool Md3NavigationItemVisual::showsChevron(const NavigationItemView& view) const noexcept {
    return view.expandable && !view.compact && !view.header && !view.separator;
}

float Md3NavigationItemVisual::leadingSlotWidth(const NavigationItemView& view) const noexcept {
    return (std::max)(std::initializer_list<float>{kLeadingSize, view.leadingSize.width,
                                                   view.leadingSize.height});
}

float Md3NavigationItemVisual::trailingWidth(const NavigationItemView& view) const {
    if (view.compact || view.header || view.separator || view.trailingText.empty()) {
        return 0.0f;
    }
    return textLayout(view, view.trailingText, kTrailingScale,
                      resolvedText(view, ColorRole::OnSurfaceVariant), 0.0f)
        .width();
}

Brush Md3NavigationItemVisual::resolvedBackground(const NavigationItemView& view) const {
    if (!view.selected) {
        return host_.resolveVisualBackground(Brush::none());
    }
    return host_.resolveVisualBackground(
        view.theme.brush(ColorRole::SecondaryContainer));
}

Brush Md3NavigationItemVisual::resolvedText(const NavigationItemView& view,
                                            ColorRole role) const {
    if (!view.enabled) {
        return SolidBrush{view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha)};
    }
    const ColorRole actual = view.selected ? ColorRole::OnSecondaryContainer : role;
    return host_.resolveVisualForeground(view.theme.brush(actual));
}

Color Md3NavigationItemVisual::stateLayerColor(const NavigationItemView& view) const {
    return view.theme.color(view.selected ? ColorRole::OnSecondaryContainer
                                         : ColorRole::OnSurface);
}

TextLayout Md3NavigationItemVisual::textLayout(const NavigationItemView& view,
                                               std::string_view text,
                                               TypeScale scale,
                                               const Brush& brush,
                                               float width) const {
    const style::TypeStyle& type = view.theme.typography(scale);
    TextStyle style;
    style.font = host_.resolveVisualFont(type.font);
    style.lineHeight = type.lineHeight;
    style.letterSpacing = type.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.foreground = brush;
    return TextLayout::create(text, style, width, view.dpiScale);
}

Color Md3NavigationItemVisual::contentColor(const NavigationItemView& view) const {
    if (!view.enabled) {
        return view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha);
    }
    if (view.header) {
        return view.theme.color(ColorRole::OnSurfaceVariant);
    }
    return view.theme.color(view.selected ? ColorRole::OnSecondaryContainer
                                         : ColorRole::OnSurfaceVariant);
}

void Md3NavigationItemVisual::paintChevron(PaintContext& context,
                                           const NavigationItemView& view,
                                           const Rect& box,
                                           float progress) const {
    if (!(box.width > 0.0f) || !(box.height > 0.0f)) {
        return;
    }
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
    stroke.brush = SolidBrush{view.theme.color(ColorRole::OnSurfaceVariant)};
    context.drawShape(chevron, Brush::none(), stroke);
}

Shape Md3NavigationItemVisual::surface(const NavigationItemView& view) const {
    if (view.header || view.separator) {
        return Shape{};
    }
    const Rect box = indicatorBox(view);
    const float shorter = (std::max)(
        0.0f, (std::min)((std::max)(box.width, 0.0f), (std::max)(box.height, 0.0f)));
    const float radius = view.theme.cornerRadius(ShapeScale::Full, shorter);
    return rectShape(box, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Rect Md3NavigationItemVisual::leadingBounds(const NavigationItemView& view) const {
    const Rect bounds = workBounds(view);
    if (view.compact) {
        const Rect box = indicatorBox(view);
        const float size = (std::min)(leadingSlotWidth(view),
                                      (std::min)(box.width, box.height));
        return Rect{box.x + (box.width - size) * 0.5f, box.y + (box.height - size) * 0.5f,
                    size, size};
    }
    const float size = leadingSlotWidth(view);
    const Rect box = indicatorBox(view);
    return Rect{box.x + kNavContentInset, box.y + (box.height - size) * 0.5f, size, size};
}

Size Md3NavigationItemVisual::measure(const NavigationItemView& view,
                                      Size available,
                                      std::optional<Size> content) {
    if (view.separator) {
        return Size{0.0f, kSeparatorHeight};
    }
    const float indent = static_cast<float>(levelOf(view)) * kDepthIndent;
    if (view.header) {
        const TextLayout header =
            textLayout(view, view.text, TypeScale::LabelMedium,
                       resolvedText(view, ColorRole::OnSurfaceVariant), 0.0f);
        const float start = kNavIndicatorInset + kNavContentInset + indent;
        const float end = kNavIndicatorInset + kNavContentInset;
        const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
        const float room =
            bounded > 0.0f ? (std::max)(bounded - start - end, 0.0f) : header.width();
        return Size{start + (std::min)(header.width(), room) + end, kHeaderHeight};
    }
    if (view.customBody) {
        const float bodyWidth = content.has_value() ? content->width : 0.0f;
        const float bodyHeight = content.has_value() ? content->height : 0.0f;
        const float limitedWidth =
            std::isfinite(available.width)
                ? (std::min)((std::max)(bodyWidth, 0.0f), (std::max)(available.width, 0.0f))
                : (std::max)(bodyWidth, 0.0f);
        return Size{limitedWidth, (std::max)(kOneLineHeight, bodyHeight)};
    }
    if (view.compact) {
        return Size{kNavCompactWidth, kOneLineHeight};
    }
    const float chevron = showsChevron(view) ? kChevronSize + kChevronGap : 0.0f;
    const float trailing = trailingWidth(view);
    const float start = kNavIndicatorInset + kNavContentInset + indent +
                        (view.hasLeading ? leadingSlotWidth(view) + kNavIconGap : 0.0f);
    const float end = kNavIndicatorInset + kNavContentInset + chevron +
                      (trailing > 0.0f ? kNavIconGap + trailing : 0.0f);
    const float insets = start + end;
    const TextLayout headline =
        textLayout(view, view.text, kHeadlineScale, resolvedText(view, ColorRole::OnSurface),
                   0.0f);
    float naturalText = headline.width();
    float blockHeight = headline.height();
    if (!view.supportingText.empty()) {
        const TextLayout supporting =
            textLayout(view, view.supportingText, kSupportingScale,
                       resolvedText(view, ColorRole::OnSurfaceVariant), 0.0f);
        naturalText = (std::max)(naturalText, supporting.width());
        blockHeight += supporting.height();
    }
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    const float room = bounded > 0.0f ? (std::max)(bounded - insets, 0.0f) : naturalText;
    const float textWidth = (std::min)(naturalText, room);
    float height = view.supportingText.empty() ? kOneLineHeight : kTwoLineHeight;
    height = (std::max)(height, blockHeight + 2.0f * kVerticalInset);
    if (content.has_value()) {
        height = (std::max)(height, content->height + 2.0f * kVerticalInset);
    }
    return Size{insets + textWidth, height};
}

void Md3NavigationItemVisual::stateChanged(const NavigationItemView& view) {
    if (view.header || view.separator) {
        feedback_.stateChanged(view.theme, false, false, false);
        return;
    }
    feedback_.stateChanged(view.theme, view.hovered, view.pressed, view.focused);
    if (view.expanded != expandedState_) {
        expandedState_ = view.expanded;
        const MotionToken token = view.expanded ? MotionToken::StandardDecelerate
                                                : MotionToken::StandardAccelerate;
        const detail::AnimMotion motion = detail::motionOf(view.theme, token);
        host_.animateVisual(anim::tween(expanded_, view.expanded ? 1.0f : 0.0f,
                                        motion.duration, motion.easing));
    }
}

void Md3NavigationItemVisual::pressed(const NavigationItemView& view, Point position) {
    if (view.header || view.separator) {
        return;
    }
    feedback_.pressed(position);
}

void Md3NavigationItemVisual::released(const NavigationItemView& view) {
    if (view.header || view.separator) {
        return;
    }
    feedback_.released();
}

void Md3NavigationItemVisual::paint(PaintContext& context, const NavigationItemView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    if (view.separator) {
        const float x = bounds.x + kNavContentInset;
        const float width = (std::max)(bounds.width - 2.0f * kNavContentInset, 0.0f);
        if (width > 0.0f) {
            const float y = bounds.y + (bounds.height - kSeparatorThickness) * 0.5f;
            context.drawShape(rectShape(Rect{x, y, width, kSeparatorThickness}, CornerRadii{},
                                        CornerSmoothing{}),
                              SolidBrush{view.theme.color(ColorRole::OutlineVariant)});
        }
        return;
    }
    if (view.header) {
        const float indent = static_cast<float>(levelOf(view)) * kDepthIndent;
        const float textX = bounds.x + kNavIndicatorInset + kNavContentInset + indent;
        const float textWidth = (std::max)(
            bounds.right() - kNavIndicatorInset - kNavContentInset - textX, 0.0f);
        if (textWidth > 0.0f && !view.text.empty()) {
            const Brush brush = resolvedText(view, ColorRole::OnSurfaceVariant);
            const TextLayout layout =
                textLayout(view, view.text, TypeScale::LabelMedium, brush, textWidth);
            context.drawText(layout,
                             Point{textX, bounds.y + (bounds.height - layout.height()) * 0.5f},
                             brush);
        }
        return;
    }
    if (view.expanded != expandedState_) {
        expandedState_ = view.expanded;
        expanded_.set(view.expanded ? 1.0f : 0.0f);
    }
    const Rect work = workBounds(view);
    const Shape shape = surface(view);
    const Brush container = resolvedBackground(view);
    if (!container.isNone()) {
        context.drawShape(shape, container);
    }
    if (view.enabled) {
        const Color overlay = stateLayerColor(view);
        feedback_.paintStateLayers(context, shape, overlay);
        feedback_.paintRipple(context, shape, indicatorBox(view), overlay);
    }
    if (view.customBody || view.compact) {
        return;
    }
    const Rect box = indicatorBox(view);
    const float trailing = trailingWidth(view);
    const float textX =
        work.x + kNavIndicatorInset + kNavContentInset +
        (view.hasLeading ? leadingSlotWidth(view) + kNavIconGap : 0.0f);
    float right = box.right() - kNavContentInset;
    if (showsChevron(view)) {
        const Rect chevronBox{right - kChevronSize,
                              bounds.y + (bounds.height - kChevronSize) * 0.5f,
                              kChevronSize, kChevronSize};
        paintChevron(context, view, chevronBox, expanded_.get());
        right -= kChevronSize + kChevronGap;
    }
    if (trailing > 0.0f) {
        const Brush trailingBrush = resolvedText(view, ColorRole::OnSurfaceVariant);
        const TextLayout trailingLayout =
            textLayout(view, view.trailingText, kTrailingScale, trailingBrush, 0.0f);
        context.drawText(trailingLayout,
                         Point{right - trailingLayout.width(),
                               bounds.y + (bounds.height - trailingLayout.height()) * 0.5f},
                         trailingBrush);
        right -= trailing + kNavIconGap;
    }
    const float textWidth = (std::max)(right - textX, 0.0f);
    if (textWidth > 0.0f) {
        const Brush headlineBrush = resolvedText(view, ColorRole::OnSurface);
        const TextLayout headline =
            textLayout(view, view.text, kHeadlineScale, headlineBrush, textWidth);
        float blockHeight = headline.height();
        std::optional<TextLayout> supporting;
        const Brush supportingBrush = resolvedText(view, ColorRole::OnSurfaceVariant);
        if (!view.supportingText.empty()) {
            supporting = textLayout(view, view.supportingText, kSupportingScale,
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
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<NavigationItemVisual> createNavigationItemVisual(VisualHost& host) {
    return std::make_unique<md3::Md3NavigationItemVisual>(host);
}

} // namespace jewel::style
