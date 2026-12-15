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

namespace jewel::style::md3 {
namespace {

// 度量与 MD3 文本框同一套：字段的容器、轮廓与文字都和旁边的输入框对齐，下拉框才能和
// 它们排在一条线上。圆角是形状 token 而非字面量。
constexpr float kHorizontalPadding = 12.0f;
constexpr float kVerticalPadding = 10.0f;
constexpr float kMinHeight = 40.0f;
constexpr float kMinWidth = 120.0f;
// 尾部箭头占的槽：图标本身 24 DIP，左边再留 8 DIP 与文字分开。
constexpr float kArrowSize = 24.0f;
constexpr float kArrowGap = 8.0f;
constexpr float kArrowSlot = kArrowSize + kArrowGap;
// 箭头的三角：底边宽 10、高 5，与 Material 的 `arrow_drop_down` 同形（相对图标中心）。
constexpr float kArrowHalfWidth = 5.0f;
constexpr float kArrowTop = -2.0f;
constexpr float kArrowTip = 3.0f;
// 悬停状态层强度（md-sys-state 的 hover 8%）。
constexpr float kHoverAlpha = 0.08f;
// 填充式的底部激活指示条与描边式的轮廓：静止 1 DIP、聚焦 2 DIP（MD3 的两个档位）。
constexpr float kIndicatorRest = 1.0f;
constexpr float kIndicatorFocused = 2.0f;
constexpr float kDisabledAlpha = 0.38f;
constexpr float kPi = 3.14159265358979323846f;

// MD3 的两个字段样式名，由本包解释；框架不认识它们。
enum class Variant : int {
    Filled = 0,
    Outlined = 1,
};

Variant variantOf(const ComboBoxView& view) noexcept {
    return view.variant == "outlined" ? Variant::Outlined : Variant::Filled;
}

// 绕 `centre` 旋转 `radians` 之后的点：箭头的展开态就是把三角转半圈，几何因此在
// 这里现算——不经过渲染变换，命中与绘制的坐标系保持一致。
Point rotated(Point point, Point centre, float radians) noexcept {
    const float dx = point.x - centre.x;
    const float dy = point.y - centre.y;
    const float cosine = std::cos(radians);
    const float sine = std::sin(radians);
    return Point{centre.x + dx * cosine - dy * sine, centre.y + dx * sine + dy * cosine};
}

// 朝下的实心三角；`radians` 为 π 时翻成朝上。
PathShape arrowShape(Point centre, float radians) {
    const Point baseLeft = rotated(Point{centre.x - kArrowHalfWidth, centre.y + kArrowTop},
                                   centre, radians);
    const Point tip = rotated(Point{centre.x, centre.y + kArrowTip}, centre, radians);
    const Point baseRight = rotated(Point{centre.x + kArrowHalfWidth, centre.y + kArrowTop},
                                    centre, radians);
    PathFigure figure;
    figure.startPoint = baseLeft;
    figure.isClosed = true;
    figure.segments = {
        LineSegment{.point = tip},
        LineSegment{.point = baseRight},
    };
    PathShape shape;
    shape.figures = {figure};
    return shape;
}

// MD3 的填充/描边下拉选择框：与文本框同一条字段外壳，右侧多一个会翻面的下拉箭头。
//
// 选中项、展开态与键盘语义都在控件里，实现只管把快照画出来，外加悬停、聚焦与展开三条
// 过渡。
class Md3ComboBoxVisual final : public ComboBoxVisual {
public:
    explicit Md3ComboBoxVisual(VisualHost& host)
        : host_(host), hover_(host.createAnimatedValue(0.0f)),
          focus_(host.createAnimatedValue(0.0f)), openProgress_(host.createAnimatedValue(0.0f)) {}

    Size measure(const ComboBoxView& view, Size available) override;
    Shape surface(const ComboBoxView& view) const override;
    void stateChanged(const ComboBoxView& view) override;
    void paint(PaintContext& context, const ComboBoxView& view) override;

private:
    // 容器填充：变体 + 禁用态一起决定。
    Brush containerFill(const ComboBoxView& view) const;
    // 轮廓（描边式）或激活指示条（填充式）的当前颜色角色。
    ColorRole indicatorRole(const ComboBoxView& view) const;
    // 显示文字的颜色：占位文本弱一档，禁用态整段降到 38%。
    Brush textBrush(const ComboBoxView& view) const;
    // 尾部箭头的颜色：禁用态同样降到 38%。
    Brush arrowBrush(const ComboBoxView& view) const;
    // `BodyLarge` 字号下的文字布局，按 `width` 限量（单行、不折行，超出的部分裁掉）。
    TextLayout labelLayout(const ComboBoxView& view, float width) const;
    // 文字可用的矩形（字段去掉左右内边距与尾部箭头的槽）。
    Rect textBox(const ComboBoxView& view) const;
    // 尾部箭头图标的中心。
    Point arrowCentre(const ComboBoxView& view) const;

    VisualHost& host_;
    // 悬停/聚焦/展开的过渡进度：0 静止、1 完全生效。不是属性，只在绘制时读。
    anim::AnimatedValue<float> hover_;
    anim::AnimatedValue<float> focus_;
    anim::AnimatedValue<float> openProgress_;
    // 上一次见到的状态：各自独立，只在本组真的变了时才重起动画。
    bool hovered_ = false;
    bool focused_ = false;
    bool open_ = false;
};

Rect Md3ComboBoxVisual::textBox(const ComboBoxView& view) const {
    const Rect bounds = view.bounds;
    return Rect{bounds.x + kHorizontalPadding,
                bounds.y + kVerticalPadding,
                (std::max)(bounds.width - 2.0f * kHorizontalPadding - kArrowSlot, 0.0f),
                (std::max)(bounds.height - 2.0f * kVerticalPadding, 0.0f)};
}

Point Md3ComboBoxVisual::arrowCentre(const ComboBoxView& view) const {
    // 图标槽贴着右内边距，垂直居中。
    return Point{view.bounds.x + view.bounds.width - kHorizontalPadding - kArrowSize * 0.5f,
                 view.bounds.y + view.bounds.height * 0.5f};
}

TextLayout Md3ComboBoxVisual::labelLayout(const ComboBoxView& view, float width) const {
    const style::TypeStyle& body = view.theme.typography(style::TypeScale::BodyLarge);
    TextStyle style;
    style.font = host_.resolveVisualFont(body.font);
    style.lineHeight = body.lineHeight;
    style.letterSpacing = body.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.foreground = textBrush(view);
    return TextLayout::create(view.text, style, width, view.dpiScale);
}

Brush Md3ComboBoxVisual::containerFill(const ComboBoxView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        // MD3 禁用容器：on-surface 的 4% 铺在下面，文字再降到 38%。
        return SolidBrush{theme.color(style::ColorRole::OnSurface).withAlpha(0.04f)};
    }
    if (variantOf(view) == Variant::Outlined) {
        // 描边式的容器是透明的：只画轮廓，背景交给下面的内容。
        return Brush::none();
    }
    return host_.resolveVisualBackground(
        theme.brush(style::ColorRole::SurfaceContainerHighest));
}

ColorRole Md3ComboBoxVisual::indicatorRole(const ComboBoxView& view) const {
    if (!view.enabled) {
        return style::ColorRole::OnSurface;
    }
    if (view.focused || view.hovered) {
        return style::ColorRole::Primary;
    }
    // MD3：填充式的激活指示条静止时是 `OnSurfaceVariant`，描边式的静止轮廓是 `Outline`。
    return variantOf(view) == Variant::Filled ? style::ColorRole::OnSurfaceVariant
                                              : style::ColorRole::Outline;
}

Brush Md3ComboBoxVisual::textBrush(const ComboBoxView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return SolidBrush{theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledAlpha)};
    }
    const ColorRole role =
        view.placeholder ? style::ColorRole::OnSurfaceVariant : style::ColorRole::OnSurface;
    return host_.resolveVisualForeground(theme.brush(role));
}

Brush Md3ComboBoxVisual::arrowBrush(const ComboBoxView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return SolidBrush{theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledAlpha)};
    }
    return host_.resolveVisualForeground(theme.brush(style::ColorRole::OnSurfaceVariant));
}

Size Md3ComboBoxVisual::measure(const ComboBoxView& view, Size available) {
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    const float fieldWidth = bounded > 0.0f ? bounded : 0.0f;
    const float textWidth = (std::max)(fieldWidth - 2.0f * kHorizontalPadding - kArrowSlot, 0.0f);
    const TextLayout label = labelLayout(view, textWidth);
    const float natural = label.width() + 2.0f * kHorizontalPadding + kArrowSlot;
    const float width = (std::max)((std::max)(natural, kMinWidth), fieldWidth);
    const float height = (std::max)(label.height() + 2.0f * kVerticalPadding, kMinHeight);
    return Size{width, height};
}

Shape Md3ComboBoxVisual::surface(const ComboBoxView& view) const {
    // 填充式只有上圆角（MD3 filled），描边式四角都圆。
    CornerRadii corners = host_.resolveVisualCorners(
        CornerRadii::uniform(view.theme.cornerRadius(style::ShapeScale::ExtraSmall)));
    if (variantOf(view) == Variant::Filled) {
        corners.bottomLeft = 0.0f;
        corners.bottomRight = 0.0f;
    }
    return rectShape(view.bounds, corners, host_.resolveVisualSmoothing(CornerSmoothing{}));
}

void Md3ComboBoxVisual::stateChanged(const ComboBoxView& view) {
    // 三组状态各自独立：只有本组真的变了才重起动画。
    if (view.hovered != hovered_) {
        hovered_ = view.hovered;
        const style::MotionToken token = view.hovered ? style::MotionToken::StandardDecelerate
                                                      : style::MotionToken::StandardAccelerate;
        const detail::AnimMotion motion = detail::motionOf(view.theme, token);
        host_.animateVisual(
            anim::tween(hover_, view.hovered ? 1.0f : 0.0f, motion.duration, motion.easing));
    }
    if (view.focused != focused_) {
        focused_ = view.focused;
        const style::MotionToken token = view.focused ? style::MotionToken::StandardDecelerate
                                                      : style::MotionToken::StandardAccelerate;
        const detail::AnimMotion motion = detail::motionOf(view.theme, token);
        host_.animateVisual(
            anim::tween(focus_, view.focused ? 1.0f : 0.0f, motion.duration, motion.easing));
    }
    if (view.open != open_) {
        open_ = view.open;
        const style::MotionToken token = view.open ? style::MotionToken::StandardDecelerate
                                                   : style::MotionToken::StandardAccelerate;
        const detail::AnimMotion motion = detail::motionOf(view.theme, token);
        host_.animateVisual(
            anim::tween(openProgress_, view.open ? 1.0f : 0.0f, motion.duration, motion.easing));
    }
}

void Md3ComboBoxVisual::paint(PaintContext& context, const ComboBoxView& view) {
    const Theme& theme = view.theme;
    const Shape background = surface(view);
    const Rect bounds = view.bounds;

    const Brush container = containerFill(view);
    if (!container.isNone()) {
        context.drawShape(background, container);
    }
    // 悬停状态层：同一轮廓上再叠一层半透明填充，不建图层、不改几何。
    if (const float hover = hover_.get(); hover > 0.0f && view.enabled) {
        context.drawShape(background, SolidBrush{theme.color(style::ColorRole::OnSurface)
                                                     .withAlpha(kHoverAlpha * hover)});
    }

    // 轮廓与激活指示条：两者都从"静止"过渡到"聚焦"，因此用同一个进度画两层——
    // 底层的弱色始终在，聚焦色按进度叠上去，颜色就不需要在两种画刷之间插值。
    const float progress = focus_.get();
    const ColorRole role = indicatorRole(view);
    const Brush restBrush = SolidBrush{theme.color(role).withAlpha(view.enabled ? 1.0f
                                                                                : kDisabledAlpha)};
    if (variantOf(view) == Variant::Filled) {
        // 底部激活指示条：静止 1 DIP、聚焦 2 DIP，宽度铺满。
        const float thickness = kIndicatorRest + (kIndicatorFocused - kIndicatorRest) * progress;
        const Rect rule{bounds.x, bounds.bottom() - thickness, bounds.width, thickness};
        context.drawShape(rectShape(rule), restBrush);
        if (progress > 0.0f && view.enabled) {
            context.drawShape(rectShape(rule), SolidBrush{theme.color(style::ColorRole::Primary)
                                                              .withAlpha(progress)});
        }
    } else {
        // 描边式：四周轮廓，宽度与颜色同样按聚焦进度过渡。
        const float thickness = kIndicatorRest + (kIndicatorFocused - kIndicatorRest) * progress;
        BorderStyle outline;
        for (const BorderEdge edge : {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom,
                                      BorderEdge::Left}) {
            outline.edge(edge).width = thickness;
            outline.edge(edge).brush = restBrush;
        }
        const BorderStyle border = host_.resolveVisualBorder(outline);
        if (!border.isEmpty()) {
            context.drawBorder(background, border);
        }
        if (progress > 0.0f && view.enabled) {
            BorderStyle focused;
            for (const BorderEdge edge : {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom,
                                          BorderEdge::Left}) {
                focused.edge(edge).width = thickness;
                focused.edge(edge).brush = SolidBrush{theme.color(style::ColorRole::Primary)
                                                          .withAlpha(progress)};
            }
            if (const BorderStyle overlay = host_.resolveVisualBorder(focused); !overlay.isEmpty()) {
                context.drawBorder(background, overlay);
            }
        }
    }

    const Rect content = textBox(view);
    if (!content.isEmpty()) {
        const TextLayout label = labelLayout(view, content.width);
        const float originY = content.y + (content.height - label.height()) * 0.5f;
        context.pushClip(rectShape(content));
        context.drawText(label, Point{content.x, originY});
        context.popClip();
    }

    // 尾部箭头：展开进度把三角转半圈，动画由 `stateChanged()` 推进。
    const PathShape arrow = arrowShape(arrowCentre(view), kPi * openProgress_.get());
    context.drawShape(arrow, arrowBrush(view));
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ComboBoxVisual> createComboBoxVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ComboBoxVisual>(host);
}

} // namespace jewel::style
