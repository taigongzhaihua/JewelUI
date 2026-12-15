#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

#include "interaction_feedback.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 Expressive 分裂按钮（`SplitButtonSmallTokens`）：容器 40 DIP 高，两段之间 2 DIP 缝；
// 主段水平内边距前 16 / 后 12，下拉段 13 + 22 DIP 箭头 + 13 = 48 DIP 宽。
constexpr float kMinHeight = 40.0f;
constexpr float kMinLeadingWidth = 64.0f;
constexpr float kLeadingStartPadding = 16.0f;
constexpr float kLeadingEndPadding = 12.0f;
constexpr float kTrailingPadding = 13.0f;
constexpr float kTrailingIconSize = 22.0f;
constexpr float kTrailingWidth = 2.0f * kTrailingPadding + kTrailingIconSize;
constexpr float kBetweenSpace = 2.0f;
constexpr float kVerticalPadding = 10.0f;

// 内圆角：静止 `corner-extra-small`（4 DIP），悬停/按下展开到 `corner-medium`（12 DIP）；
// 外圆角始终是 `corner-full`（40 DIP 高时 20 DIP）。数值从主题取，这里只管动画进度。

// 轮廓宽度：MD3 `outline-width` 是 1 DIP。
constexpr float kOutlineWidth = 1.0f;

// 焦点环外扩与按钮、分段按钮同值（规格 2 DIP，取 3.5 让带宽的两条边落在整设备像素上）。
constexpr float kFocusRingOffset = 3.5f;

// MD3 禁用态：容器 `on-surface` 12%、内容 38%，与按钮、芯片同一组 alpha。
constexpr float kDisabledContainerAlpha = 0.12f;
constexpr float kDisabledContentAlpha = 0.38f;

// 箭头的三角：底边宽 10、高 5，与 Material 的 `arrow_drop_down` 同形（24 DIP 参考框，
// 相对图标中心），按 22 DIP 的图标尺寸等比缩放。
constexpr float kArrowReferenceSize = 24.0f;
constexpr float kArrowHalfWidth = 5.0f;
constexpr float kArrowTop = -2.0f;
constexpr float kArrowTip = 3.0f;

// MD3 的四个分裂按钮样式名，由本包解释；框架不认识它们。没有 `"text"`：MD3 的文本按钮
// 没有分裂形式，空串与不认识的名字落到默认的 `"filled"`。
enum class Variant : int {
    Filled = 0,
    Tonal = 1,
    Outlined = 2,
    Elevated = 3,
};

Variant variantOf(const SplitButtonView& view) noexcept {
    if (view.variant == "tonal") {
        return Variant::Tonal;
    }
    if (view.variant == "outlined") {
        return Variant::Outlined;
    }
    if (view.variant == "elevated") {
        return Variant::Elevated;
    }
    return Variant::Filled;
}

// 两个高度层级之间按进度过渡：SDF 阴影只有颜色 alpha、过渡半径与偏移三项，逐项插值即可。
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

// 两段的矩形：下拉段固定 48 DIP 宽，缝 2 DIP 固定；放不下时先收下拉段，再收主段。
struct SegmentRects {
    Rect leading;
    Rect trailing;
};

SegmentRects splitRects(const SplitButtonView& view) {
    const Rect& bounds = view.bounds;
    const float width = (std::max)(bounds.width, 0.0f);
    const float gap = width > kBetweenSpace ? kBetweenSpace : 0.0f;
    const float trailingWidth =
        (std::min)(kTrailingWidth, (std::max)(width - gap, 0.0f));
    const float leadingWidth = (std::max)(width - gap - trailingWidth, 0.0f);
    return SegmentRects{
        Rect{bounds.x, bounds.y, leadingWidth, bounds.height},
        Rect{bounds.x + leadingWidth + gap, bounds.y, trailingWidth, bounds.height},
    };
}

// 朝下的实心三角（Material `arrow_drop_down`），中心落在下拉段正中。
PathShape arrowShape(Point centre) {
    const float scale = kTrailingIconSize / kArrowReferenceSize;
    const Point baseLeft{centre.x - kArrowHalfWidth * scale, centre.y + kArrowTop * scale};
    const Point tip{centre.x, centre.y + kArrowTip * scale};
    const Point baseRight{centre.x + kArrowHalfWidth * scale, centre.y + kArrowTop * scale};
    PathFigure figure;
    figure.startPoint = baseLeft;
    figure.isClosed = true;
    figure.segments = {LineSegment{.point = tip}, LineSegment{.point = baseRight}};
    PathShape shape;
    shape.figures = {figure};
    return shape;
}

// MD3 的填充/色调/描边/抬升分裂按钮外观。
//
// 动画状态归它自己：两段各有一份 `InteractionFeedback`（状态层、水波纹与焦点环与按钮、
// 分段按钮同一份实现），另有两条内圆角变形进度。控件只告诉它"指针在哪段、按着哪段"。
class Md3SplitButtonVisual final : public SplitButtonVisual {
public:
    explicit Md3SplitButtonVisual(VisualHost& host)
        : host_(host),
          leading_(host),
          trailing_(host),
          leadingInner_(host.createAnimatedValue(0.0f)),
          trailingInner_(host.createAnimatedValue(0.0f)) {}

    Size measure(const SplitButtonView& view, Size available) override;
    Shape surface(const SplitButtonView& view) const override;
    int segmentAt(const SplitButtonView& view, Point position) const override;
    void stateChanged(const SplitButtonView& view) override;
    void pressed(const SplitButtonView& view, Point position) override;
    void released(const SplitButtonView& view) override;
    void paint(PaintContext& context, const SplitButtonView& view) override;

private:
    // 变体与状态决定的高度层级，按悬停/按下进度在两级之间过渡。
    ShadowStyle tokenShadow(const SplitButtonView& view) const;
    // 变体给的轮廓令牌；空表示没有轮廓（只有描边式有）。
    BorderStyle tokenBorder(const SplitButtonView& view) const;
    // 变体决定容器与内容角色：填充式/色调式有容器，描边式透明，抬升式用低层表面色。
    std::optional<ColorRole> containerRole(const SplitButtonView& view) const;
    ColorRole contentRole(const SplitButtonView& view) const;
    Brush resolvedBackground(const SplitButtonView& view) const;
    Brush resolvedForeground(const SplitButtonView& view) const;
    // 某个段的容器轮廓：外角圆头，内角随变形进度在 4..12 DIP 之间。
    Shape segmentShape(const SplitButtonView& view, const Rect& rect, bool leading) const;
    float innerRadius(const SplitButtonView& view, const Rect& rect, float progress) const;
    // 主题 `LabelLarge` 字号下的标签布局，按 `width` 换行。
    TextLayout labelLayout(const SplitButtonView& view, float width) const;
    // 内圆角变形：`active` 变一次起一条过渡，重复通知幂等。
    void morphInner(anim::AnimatedValue<float>& value,
                    bool& active,
                    const Theme& theme,
                    bool next);

    VisualHost& host_;
    InteractionFeedback leading_;
    InteractionFeedback trailing_;
    anim::AnimatedValue<float> leadingInner_;
    anim::AnimatedValue<float> trailingInner_;
    bool leadingActive_ = false;
    bool trailingActive_ = false;
    // 水波纹属于按下的那一段：记下它，松开后仍在原段补齐并淡出。
    int rippleSegment_ = SplitButtonView::kNoSegment;
};

std::optional<ColorRole> Md3SplitButtonVisual::containerRole(
    const SplitButtonView& view) const {
    switch (variantOf(view)) {
    case Variant::Filled:
        return ColorRole::Primary;
    case Variant::Tonal:
        return ColorRole::SecondaryContainer;
    case Variant::Outlined:
        // 透明：内容就是标签与箭头本身。
        return std::nullopt;
    case Variant::Elevated:
        return ColorRole::SurfaceContainerLow;
    }
    return ColorRole::Primary;
}

ColorRole Md3SplitButtonVisual::contentRole(const SplitButtonView& view) const {
    switch (variantOf(view)) {
    case Variant::Filled:
        return ColorRole::OnPrimary;
    case Variant::Tonal:
        return ColorRole::OnSecondaryContainer;
    case Variant::Outlined:
    case Variant::Elevated:
        return ColorRole::Primary;
    }
    return ColorRole::OnPrimary;
}

Brush Md3SplitButtonVisual::resolvedBackground(const SplitButtonView& view) const {
    const Theme& theme = view.theme;
    const std::optional<ColorRole> container = containerRole(view);
    if (!view.enabled) {
        // 没有容器的样式（描边式）就是透明的；其余变体是 `on-surface` 的 12%。
        if (!container.has_value()) {
            return Brush::none();
        }
        return SolidBrush{
            theme.color(ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha)};
    }
    if (!container.has_value()) {
        return host_.resolveVisualBackground(Brush::none());
    }
    return host_.resolveVisualBackground(theme.brush(*container));
}

Brush Md3SplitButtonVisual::resolvedForeground(const SplitButtonView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return SolidBrush{
            theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha)};
    }
    return host_.resolveVisualForeground(theme.brush(contentRole(view)));
}

BorderStyle Md3SplitButtonVisual::tokenBorder(const SplitButtonView& view) const {
    if (variantOf(view) != Variant::Outlined) {
        return BorderStyle{};
    }
    // MD3：1 DIP `outline`，聚焦转 `primary`；悬停保持 `outline`。
    const ColorRole role = !view.enabled  ? ColorRole::OnSurface
                           : view.focused ? ColorRole::Primary
                                          : ColorRole::Outline;
    const float alpha = view.enabled ? 1.0f : kDisabledContainerAlpha;
    BorderStyle outline;
    for (const BorderEdge edge :
         {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
        outline.edge(edge).width = kOutlineWidth;
        outline.edge(edge).brush = SolidBrush{view.theme.color(role).withAlpha(alpha)};
    }
    return outline;
}

ShadowStyle Md3SplitButtonVisual::tokenShadow(const SplitButtonView& view) const {
    // 高度属于整只控件：任一段悬停都抬升，任一段按下都回落。
    if (!view.enabled) {
        return ShadowStyle{};
    }
    const float hover = (std::max)(leading_.hoverProgress(), trailing_.hoverProgress());
    const float press = (std::max)(leading_.pressProgress(), trailing_.pressProgress());
    const Theme& theme = view.theme;
    switch (variantOf(view)) {
    case Variant::Elevated: {
        const ShadowStyle base = theme.elevation(ElevationLevel::Level1).toShadow();
        const ShadowStyle hovered = theme.elevation(ElevationLevel::Level2).toShadow();
        return blendShadow(base, hovered, hover * (1.0f - press));
    }
    case Variant::Filled:
    case Variant::Tonal: {
        const ShadowStyle base = theme.elevation(ElevationLevel::Level0).toShadow();
        const ShadowStyle hovered = theme.elevation(ElevationLevel::Level1).toShadow();
        return blendShadow(base, hovered, hover * (1.0f - press));
    }
    case Variant::Outlined:
        return ShadowStyle{};
    }
    return ShadowStyle{};
}

float Md3SplitButtonVisual::innerRadius(const SplitButtonView& view,
                                        const Rect& rect,
                                        float progress) const {
    // 静止 `extra-small`（4 DIP），悬停/按下 `medium`（12 DIP）；再夹到短边一半。
    const float rest = view.theme.cornerRadius(ShapeScale::ExtraSmall);
    const float expanded = view.theme.cornerRadius(ShapeScale::Medium);
    const float radius = rest + (expanded - rest) * std::clamp(progress, 0.0f, 1.0f);
    const float half = (std::max)((std::min)(rect.width, rect.height) * 0.5f, 0.0f);
    return (std::max)((std::min)(radius, half), 0.0f);
}

Shape Md3SplitButtonVisual::segmentShape(const SplitButtonView& view,
                                         const Rect& rect,
                                         bool leading) const {
    const float shorter = (std::max)((std::min)(rect.width, rect.height), 0.0f);
    const float outer = (std::min)(view.theme.cornerRadius(ShapeScale::Full, shorter),
                                   shorter * 0.5f);
    const float inner =
        innerRadius(view, rect, leading ? leadingInner_.get() : trailingInner_.get());
    CornerRadii corners;
    if (leading) {
        corners.topLeft = outer;
        corners.bottomLeft = outer;
        corners.topRight = inner;
        corners.bottomRight = inner;
    } else {
        corners.topRight = outer;
        corners.bottomRight = outer;
        corners.topLeft = inner;
        corners.bottomLeft = inner;
    }
    return rectShape(rect, host_.resolveVisualCorners(corners),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Shape Md3SplitButtonVisual::surface(const SplitButtonView& view) const {
    const float shorter =
        (std::max)((std::min)(view.bounds.width, view.bounds.height), 0.0f);
    const float outer = (std::min)(view.theme.cornerRadius(ShapeScale::Full, shorter),
                                   shorter * 0.5f);
    return rectShape(view.bounds, host_.resolveVisualCorners(CornerRadii::uniform(outer)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

TextLayout Md3SplitButtonVisual::labelLayout(const SplitButtonView& view, float width) const {
    const TypeStyle& label = view.theme.typography(TypeScale::LabelLarge);
    TextStyle style;
    style.font = host_.resolveVisualFont(label.font);
    style.lineHeight = label.lineHeight;
    style.letterSpacing = label.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.foreground = resolvedForeground(view);
    return TextLayout::create(view.text, style, width, view.dpiScale);
}

Size Md3SplitButtonVisual::measure(const SplitButtonView& view, Size available) {
    // 标签要自己的自然宽度，只有被挤窄时才收：`TextLayout` 会把给定宽度报成盒宽，
    // 所以自然宽度来自不限宽的排版。
    const TextLayout natural = labelLayout(view, 0.0f);
    const float inset = kLeadingStartPadding + kLeadingEndPadding;
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    const float room =
        bounded > 0.0f
            ? (std::max)(bounded - kBetweenSpace - kTrailingWidth - inset, 0.0f)
            : natural.width();
    const float labelWidth = (std::min)(natural.width(), room);
    const float leadingWidth = (std::max)(labelWidth + inset, kMinLeadingWidth);
    float height = (std::max)(natural.height() + 2.0f * kVerticalPadding, kMinHeight);
    return Size{leadingWidth + kBetweenSpace + kTrailingWidth, height};
}

void Md3SplitButtonVisual::morphInner(anim::AnimatedValue<float>& value,
                                      bool& active,
                                      const Theme& theme,
                                      bool next) {
    if (active == next) {
        return;
    }
    active = next;
    // 展开用标准减速、收回去用标准加速（设计 08 §5.5），与按钮的圆角形变同一条曲线。
    const MotionToken token = next ? MotionToken::StandardDecelerate
                                   : MotionToken::StandardAccelerate;
    const detail::AnimMotion motion = detail::motionOf(theme, token);
    host_.animateVisual(
        anim::tween(value, next ? 1.0f : 0.0f, motion.duration, motion.easing));
}

void Md3SplitButtonVisual::stateChanged(const SplitButtonView& view) {
    const bool leadingHover = view.hoveredSegment == SplitButtonView::kMainSegment;
    const bool leadingPress = view.pressedSegment == SplitButtonView::kMainSegment;
    const bool trailingHover = view.hoveredSegment == SplitButtonView::kMenuSegment;
    const bool trailingPress = view.pressedSegment == SplitButtonView::kMenuSegment;
    // 两段各有一份反馈：跨段移动时一段淡出、另一段淡入，互不打断；焦点层两段都亮。
    leading_.stateChanged(view.theme, leadingHover, leadingPress, view.focused);
    trailing_.stateChanged(view.theme, trailingHover, trailingPress, view.focused);
    morphInner(leadingInner_, leadingActive_, view.theme, leadingHover || leadingPress);
    // 菜单展开期间下拉段保持展开态的内圆角：指针移进菜单后它不该缩回去。
    morphInner(trailingInner_, trailingActive_, view.theme,
               trailingHover || trailingPress || view.open);
}

void Md3SplitButtonVisual::pressed(const SplitButtonView& view, Point position) {
    rippleSegment_ = view.pressedSegment >= 0 ? view.pressedSegment : segmentAt(view, position);
    if (rippleSegment_ == SplitButtonView::kMainSegment) {
        leading_.pressed(position);
    } else if (rippleSegment_ == SplitButtonView::kMenuSegment) {
        trailing_.pressed(position);
    }
}

void Md3SplitButtonVisual::released(const SplitButtonView& view) {
    (void)view;
    if (rippleSegment_ == SplitButtonView::kMainSegment) {
        leading_.released();
    } else if (rippleSegment_ == SplitButtonView::kMenuSegment) {
        trailing_.released();
    }
}

int Md3SplitButtonVisual::segmentAt(const SplitButtonView& view, Point position) const {
    if (!view.bounds.contains(position)) {
        return SplitButtonView::kNoSegment;
    }
    const SegmentRects rects = splitRects(view);
    // 半开区间：2 DIP 缝隙里的点归右侧的下拉段（与分段按钮的分隔线同一条规则）。
    return position.x < rects.leading.x + rects.leading.width
               ? SplitButtonView::kMainSegment
               : SplitButtonView::kMenuSegment;
}

void Md3SplitButtonVisual::paint(PaintContext& context, const SplitButtonView& view) {
    const SegmentRects rects = splitRects(view);
    const Shape leadingShape = segmentShape(view, rects.leading, true);
    const Shape trailingShape = segmentShape(view, rects.trailing, false);

    // 高度层级先画：阴影必须压在容器下面，否则会把按钮自己涂暗。两段各画一次。
    const ShadowStyle shadow = host_.resolveVisualShadow(tokenShadow(view));
    if (!shadow.isEmpty()) {
        context.drawShadow(leadingShape, shadow);
        context.drawShadow(trailingShape, shadow);
    }
    const Brush background = resolvedBackground(view);
    if (!background.isNone()) {
        context.drawShape(leadingShape, background);
        context.drawShape(trailingShape, background);
    }
    // 状态层（悬停 8% / 焦点 12%）与水波纹按段画：每段按自己的轮廓裁剪，颜色与内容同色。
    const Color overlay = view.theme.color(contentRole(view));
    leading_.paintStateLayers(context, leadingShape, overlay);
    trailing_.paintStateLayers(context, trailingShape, overlay);
    leading_.paintRipple(context, leadingShape, rects.leading, overlay);
    trailing_.paintRipple(context, trailingShape, rects.trailing, overlay);
    // 描边式的轮廓：两段各画自己的 1 DIP 轮廓（含内角），禁用时压到 12%。
    const BorderStyle border = host_.resolveVisualBorder(tokenBorder(view));
    if (!border.isEmpty()) {
        context.drawBorder(leadingShape, border);
        context.drawBorder(trailingShape, border);
    }
    // 焦点环沿整只控件的外轮廓：只有一个焦点停靠点，环就不该按段断开。
    if (view.enabled) {
        leading_.paintFocus(context, view.theme, surface(view), kFocusRingOffset);
    }
    if (!view.text.empty() && rects.leading.width > 0.0f) {
        const Rect inner{
            rects.leading.x + kLeadingStartPadding,
            rects.leading.y + kVerticalPadding,
            (std::max)(
                rects.leading.width - kLeadingStartPadding - kLeadingEndPadding, 0.0f),
            (std::max)(rects.leading.height - 2.0f * kVerticalPadding, 0.0f)};
        if (inner.width > 0.0f) {
            const TextLayout label = labelLayout(view, inner.width);
            const float inkWidth = (std::min)(labelLayout(view, 0.0f).width(), inner.width);
            const Point origin{
                inner.x + (inner.width - inkWidth) * 0.5f,
                inner.y + (std::max)((inner.height - label.height()) * 0.5f, 0.0f)};
            context.drawText(label, origin, resolvedForeground(view));
        }
    }
    if (rects.trailing.width > 0.0f) {
        const Point centre{rects.trailing.x + rects.trailing.width * 0.5f,
                           rects.trailing.y + rects.trailing.height * 0.5f};
        context.drawShape(arrowShape(centre), resolvedForeground(view));
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<SplitButtonVisual> createSplitButtonVisual(VisualHost& host) {
    return std::make_unique<md3::Md3SplitButtonVisual>(host);
}

} // namespace jewel::style
