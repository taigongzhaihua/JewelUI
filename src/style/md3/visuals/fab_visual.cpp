#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>

#include "interaction_feedback.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 FAB 几何（md-comp-fab / md-comp-extended-fab）：
// small 40、regular 56、large 96；extended 高 56、最小宽 80、leading 16 / trailing 20、
// 图标与标签间距 12；图标 24（large 36）。
constexpr float kSmallSide = 40.0f;
constexpr float kRegularSide = 56.0f;
constexpr float kLargeSide = 96.0f;
constexpr float kExtendedHeight = 56.0f;
constexpr float kExtendedMinWidth = 80.0f;
constexpr float kExtendedLeading = 16.0f;
constexpr float kExtendedTrailing = 20.0f;
constexpr float kExtendedGap = 12.0f;
constexpr float kIconSmall = 24.0f;
constexpr float kIconRegular = 24.0f;
constexpr float kIconLarge = 36.0f;
constexpr float kIconExtended = 24.0f;

// MD3 禁用态：容器 `on-surface` 12%、内容 38%，且没有阴影。
constexpr float kDisabledContainerAlpha = 0.12f;
constexpr float kDisabledContentAlpha = 0.38f;

// 与按钮、图标按钮一致的焦点环外扩量。
constexpr float kFocusRingOffset = 3.5f;

bool isExtended(const FabView& view) noexcept {
    return view.size == FabSize::Extended || !view.label.empty();
}

float iconSizeOf(const FabView& view) noexcept {
    if (isExtended(view)) {
        return kIconExtended;
    }
    switch (view.size) {
    case FabSize::Small:
        return kIconSmall;
    case FabSize::Regular:
        return kIconRegular;
    case FabSize::Large:
        return kIconLarge;
    case FabSize::Extended:
        return kIconExtended;
    }
    return kIconRegular;
}

float sideOf(const FabView& view) noexcept {
    switch (view.size) {
    case FabSize::Small:
        return kSmallSide;
    case FabSize::Large:
        return kLargeSide;
    case FabSize::Regular:
    case FabSize::Extended:
        return kRegularSide;
    }
    return kRegularSide;
}

ShapeScale cornerScaleOf(const FabView& view) noexcept {
    if (isExtended(view)) {
        return ShapeScale::Large;
    }
    switch (view.size) {
    case FabSize::Small:
        return ShapeScale::Medium;
    case FabSize::Large:
        return ShapeScale::ExtraLarge;
    case FabSize::Regular:
    case FabSize::Extended:
        return ShapeScale::Large;
    }
    return ShapeScale::Large;
}

ColorRole containerRole(const FabView& view) noexcept {
    if (view.variant == "secondary") {
        return ColorRole::SecondaryContainer;
    }
    if (view.variant == "tertiary") {
        return ColorRole::TertiaryContainer;
    }
    if (view.variant == "surface") {
        return ColorRole::SurfaceContainerHigh;
    }
    return ColorRole::PrimaryContainer;
}

ColorRole contentRole(const FabView& view) noexcept {
    if (view.variant == "secondary") {
        return ColorRole::OnSecondaryContainer;
    }
    if (view.variant == "tertiary") {
        return ColorRole::OnTertiaryContainer;
    }
    if (view.variant == "surface") {
        return ColorRole::Primary;
    }
    return ColorRole::OnPrimaryContainer;
}

ShadowStyle blendShadow(const ShadowStyle& from, const ShadowStyle& to, float t) {
    const float clamped = std::clamp(t, 0.0f, 1.0f);
    ShadowStyle result;
    result.color = Color{from.color.r + (to.color.r - from.color.r) * clamped,
                         from.color.g + (to.color.g - from.color.g) * clamped,
                         from.color.b + (to.color.b - from.color.b) * clamped,
                         from.color.a + (to.color.a - from.color.a) * clamped};
    result.blurRadius = from.blurRadius + (to.blurRadius - from.blurRadius) * clamped;
    result.offset = Point{from.offset.x + (to.offset.x - from.offset.x) * clamped,
                          from.offset.y + (to.offset.y - from.offset.y) * clamped};
    return result;
}

struct Layout {
    Rect icon;
    Rect label;
    float labelWidth = 0.0f;
    bool hasIcon = false;
    bool hasLabel = false;
};

// MD3 的悬浮操作按钮外观。
//
// 容器、阴影、状态层、水波纹、焦点环与标签都归它画；图标是挂载的子元素，由控件按
// `iconBounds()` 摆放并写入 `contentColor()`。悬停/按下/焦点的过渡复用与按钮、芯片同一份
// `InteractionFeedback`，因此反馈强度与其它 MD3 控件逐值一致。
class Md3FabVisual final : public FabVisual {
public:
    explicit Md3FabVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const FabView& view, Size available, std::optional<Size> content) override;
    Rect iconBounds(const FabView& view) const override;
    Shape surface(const FabView& view) const override;
    void stateChanged(const FabView& view) override;
    void pressed(const FabView& view, Point position) override;
    void released(const FabView& view) override;
    Color contentColor(const FabView& view) const override;
    void paint(PaintContext& context, const FabView& view) override;

private:
    Layout layoutOf(const FabView& view) const;
    TextLayout layoutText(const FabView& view, std::string_view text, float width) const;
    Brush resolvedBackground(const FabView& view) const;
    Brush resolvedForeground(const FabView& view) const;
    ShadowStyle tokenShadow(const FabView& view) const;

    VisualHost& host_;
    InteractionFeedback feedback_;
};

TextLayout Md3FabVisual::layoutText(const FabView& view,
                                    std::string_view text,
                                    float width) const {
    const TypeStyle& type = view.theme.typography(TypeScale::LabelLarge);
    TextStyle style;
    style.font = host_.resolveVisualFont(type.font);
    style.lineHeight = type.lineHeight;
    style.letterSpacing = type.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.maxLines = 1;
    style.trimming = TextTrimming::CharacterEllipsis;
    style.foreground = resolvedForeground(view);
    return TextLayout::create(text, style, width, view.dpiScale);
}

Layout Md3FabVisual::layoutOf(const FabView& view) const {
    Layout out;
    const Rect bounds = view.bounds;
    out.hasIcon = view.hasIcon;
    out.hasLabel = !view.label.empty();
    const float iconSize = iconSizeOf(view);

    if (!isExtended(view)) {
        if (out.hasIcon) {
            out.icon = Rect{bounds.x + (bounds.width - iconSize) * 0.5f,
                            bounds.y + (bounds.height - iconSize) * 0.5f,
                            iconSize,
                            iconSize};
        }
        return out;
    }

    if (!out.hasLabel) {
        if (out.hasIcon) {
            out.icon = Rect{bounds.x + (bounds.width - iconSize) * 0.5f,
                            bounds.y + (bounds.height - iconSize) * 0.5f,
                            iconSize,
                            iconSize};
        }
        return out;
    }

    const float innerWidth =
        (std::max)(bounds.width - kExtendedLeading - kExtendedTrailing, 0.0f);
    const float gap = out.hasIcon ? kExtendedGap : 0.0f;
    const float naturalLabel = layoutText(view, view.label, 0.0f).width();
    const float room =
        (std::max)(innerWidth - (out.hasIcon ? iconSize + gap : 0.0f), 0.0f);
    const float labelWidth = (std::min)(naturalLabel, room);
    const float groupWidth = (out.hasIcon ? iconSize : 0.0f) + gap + labelWidth;
    const float groupX =
        bounds.x + kExtendedLeading + (std::max)(innerWidth - groupWidth, 0.0f) * 0.5f;
    if (out.hasIcon) {
        out.icon = Rect{groupX, bounds.y + (bounds.height - iconSize) * 0.5f, iconSize,
                        iconSize};
    }
    const TextLayout label = layoutText(view, view.label, labelWidth);
    out.labelWidth = labelWidth;
    out.label = Rect{groupX + (out.hasIcon ? iconSize + gap : 0.0f),
                     bounds.y + (bounds.height - label.height()) * 0.5f,
                     labelWidth, label.height()};
    return out;
}

Size Md3FabVisual::measure(const FabView& view,
                           Size available,
                           std::optional<Size> content) {
    (void)content;
    if (!isExtended(view)) {
        const float side = sideOf(view);
        return Size{side, side};
    }
    const bool hasIcon = view.hasIcon;
    const bool hasLabel = !view.label.empty();
    const float fixed = kExtendedLeading + kExtendedTrailing +
                        (hasIcon ? kIconExtended : 0.0f) +
                        (hasIcon && hasLabel ? kExtendedGap : 0.0f);
    float labelWidth = 0.0f;
    if (hasLabel) {
        labelWidth = layoutText(view, view.label, 0.0f).width();
    }
    float width = (std::max)(kExtendedMinWidth, fixed + labelWidth);
    if (std::isfinite(available.width)) {
        width = (std::min)(width, (std::max)(available.width, 0.0f));
    }
    return Size{width, kExtendedHeight};
}

Rect Md3FabVisual::iconBounds(const FabView& view) const {
    if (!view.hasIcon) {
        return Rect{};
    }
    return layoutOf(view).icon;
}

Shape Md3FabVisual::surface(const FabView& view) const {
    const float radius = view.theme.cornerRadius(cornerScaleOf(view));
    return rectShape(view.bounds, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Brush Md3FabVisual::resolvedBackground(const FabView& view) const {
    if (!view.enabled) {
        return SolidBrush{
            view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha)};
    }
    return host_.resolveVisualBackground(view.theme.brush(containerRole(view)));
}

Brush Md3FabVisual::resolvedForeground(const FabView& view) const {
    if (!view.enabled) {
        return SolidBrush{
            view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha)};
    }
    return host_.resolveVisualForeground(view.theme.brush(contentRole(view)));
}

ShadowStyle Md3FabVisual::tokenShadow(const FabView& view) const {
    if (!view.enabled) {
        return ShadowStyle{};
    }
    // MD3 FAB：静止 / 焦点 / 按下 level3，悬停升到 level4；按下时抵消悬停的抬升。
    const ShadowStyle base = view.theme.elevation(ElevationLevel::Level3).toShadow();
    const ShadowStyle hovered = view.theme.elevation(ElevationLevel::Level4).toShadow();
    return blendShadow(base, hovered,
                       feedback_.hoverProgress() * (1.0f - feedback_.pressProgress()));
}

Color Md3FabVisual::contentColor(const FabView& view) const {
    if (const std::optional<Color> flat =
            host_.resolveVisualForeground(resolvedForeground(view)).flatColor()) {
        return *flat;
    }
    if (!view.enabled) {
        return view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha);
    }
    return view.theme.color(contentRole(view));
}

void Md3FabVisual::stateChanged(const FabView& view) {
    feedback_.stateChanged(view.theme, view.hovered, view.pressed, view.focused);
}

void Md3FabVisual::pressed(const FabView& view, Point position) {
    (void)view;
    feedback_.pressed(position);
}

void Md3FabVisual::released(const FabView& view) {
    (void)view;
    feedback_.released();
}

void Md3FabVisual::paint(PaintContext& context, const FabView& view) {
    const Shape bounds = surface(view);
    const ShadowStyle shadow = host_.resolveVisualShadow(tokenShadow(view));
    if (!shadow.isEmpty()) {
        context.drawShadow(bounds, shadow);
    }
    const Brush container = resolvedBackground(view);
    if (!container.isNone()) {
        context.drawShape(bounds, container);
    }
    const Color content = contentColor(view);
    feedback_.paintStateLayers(context, bounds, content);
    feedback_.paintRipple(context, bounds, view.bounds, content);
    const BorderStyle border = host_.resolveVisualBorder(BorderStyle{});
    if (!border.isEmpty()) {
        context.drawBorder(bounds, border);
    }
    if (view.enabled) {
        feedback_.paintFocus(context, view.theme, bounds, kFocusRingOffset);
    }
    if (isExtended(view) && !view.label.empty()) {
        const Layout layout = layoutOf(view);
        if (layout.label.width > 0.0f) {
            const TextLayout label = layoutText(view, view.label, layout.labelWidth);
            context.drawText(label, Point{layout.label.x, layout.label.y},
                             resolvedForeground(view));
        }
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<FabVisual> createFabVisual(VisualHost& host) {
    return std::make_unique<md3::Md3FabVisual>(host);
}

} // namespace jewel::style
