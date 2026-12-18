#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <cmath>

namespace jewel::style::md3 {
namespace {

// MD3 填充文本框度量位于 4 DIP 网格；圆角是形状 token 而非字面量，设计语言
// 因此可以重新设计文本框。
constexpr float kHorizontalPadding = 12.0f;
constexpr float kVerticalPadding = 10.0f;
constexpr float kMinHeight = 40.0f;
constexpr float kMinWidth = 120.0f;
// 悬停状态层强度（md-sys-state 的 hover 8%）。
constexpr float kHoverAlpha = 0.08f;
// 填充式的底部激活指示条：静止 1 DIP、聚焦 2 DIP（MD3 的两个档位）。
constexpr float kIndicatorRest = 1.0f;
constexpr float kIndicatorFocused = 2.0f;

// MD3 的两个文本框样式名，由本包解释；框架不认识它们。`"bare"` 供复合控件内嵌
// （例如搜索框）：只画正文与编辑反馈，容器与状态层由外层控件负责。
enum class Variant : int {
    Filled = 0,
    Outlined = 1,
    Bare = 2,
};

Variant variantOf(const TextBoxView& view) noexcept {
    if (view.variant == "bare") {
        return Variant::Bare;
    }
    return view.variant == "outlined" ? Variant::Outlined : Variant::Filled;
}

// MD3 的填充/描边文本框外观：容器、悬停层、指示条或轮廓，以及正文、选区、组合串、
// 光标与多行滚动条。
//
// 编辑状态在控件里，实现只管把它们画出来，外加悬停与聚焦两条过渡。
class Md3TextBoxVisual final : public TextBoxVisual {
public:
    explicit Md3TextBoxVisual(VisualHost& host)
        : host_(host), hover_(host.createAnimatedValue(0.0f)),
          focus_(host.createAnimatedValue(0.0f)) {}

    Size measure(const TextBoxView& view, Size available) override;
    Rect contentBox(const TextBoxView& view) const override;
    TextStyle textStyle(const TextBoxView& view, bool placeholder) const override;
    Shape surface(const TextBoxView& view) const override;
    void stateChanged(const TextBoxView& view) override;
    void paint(PaintContext& context, const TextBoxView& view) override;

private:
    // 容器填充：变体 + 禁用态一起决定。
    Brush containerFill(const TextBoxView& view) const;
    // 轮廓（描边式）或激活指示条（填充式）的当前颜色角色。
    style::ColorRole indicatorRole(const TextBoxView& view) const;

    VisualHost& host_;
    // 悬停/焦点的过渡进度：0 静止、1 完全生效。不是属性，只在绘制时读。
    anim::AnimatedValue<float> hover_;
    anim::AnimatedValue<float> focus_;
    // 上一次见到的状态：两组各自独立，只在本组真的变了时才重起动画。
    bool hovered_ = false;
    bool focused_ = false;
};

Rect Md3TextBoxVisual::contentBox(const TextBoxView& view) const {
    const Rect bounds = view.bounds;
    if (variantOf(view) == Variant::Bare) {
        return bounds;
    }
    return Rect{bounds.x + kHorizontalPadding,
                bounds.y + kVerticalPadding,
                (std::max)(bounds.width - 2.0f * kHorizontalPadding, 0.0f),
                (std::max)(bounds.height - 2.0f * kVerticalPadding, 0.0f)};
}

TextStyle Md3TextBoxVisual::textStyle(const TextBoxView& view, bool placeholder) const {
    const Theme& theme = view.theme;
    const style::TypeStyle& body = theme.typography(style::TypeScale::BodyLarge);
    TextStyle style;
    style.font = host_.resolveVisualFont(body.font);
    style.lineHeight = body.lineHeight;
    style.letterSpacing = body.letterSpacing;
    style.foreground =
        placeholder
            ? host_.resolveVisualForeground(theme.brush(style::ColorRole::OnSurfaceVariant))
            : host_.resolveVisualForeground(theme.brush(style::ColorRole::OnSurface));
    // 禁用态整段降到 38%：与 MD3 的 disabled content 一致，控件也不再报告光标。
    if (!view.enabled) {
        style.foreground =
            SolidBrush{theme.color(style::ColorRole::OnSurface).withAlpha(0.38f)};
    }
    return style;
}

Brush Md3TextBoxVisual::containerFill(const TextBoxView& view) const {
    const Theme& theme = view.theme;
    if (variantOf(view) == Variant::Bare) {
        return Brush::none();
    }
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

style::ColorRole Md3TextBoxVisual::indicatorRole(const TextBoxView& view) const {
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

Size Md3TextBoxVisual::measure(const TextBoxView& view, Size available) {
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    const float fieldWidth = bounded > 0.0f ? bounded : 0.0f;
    if (variantOf(view) == Variant::Bare) {
        const TextLayout& layout = view.layout(fieldWidth, !view.hasText);
        const float width = std::isfinite(available.width) ? fieldWidth : layout.width();
        return Size{width, (std::max)(layout.height(), 0.0f)};
    }
    const float textWidth = (std::max)(fieldWidth - 2.0f * kHorizontalPadding, 0.0f);
    const TextLayout& layout = view.layout(textWidth, !view.hasText);
    const float width = (std::max)(fieldWidth, kMinWidth);
    const float height = (std::max)(layout.height() + 2.0f * kVerticalPadding, kMinHeight);
    // 单行按文本宽度增长；多行按可用宽度折行，高度随内容增长。
    if (!view.multiline && view.hasText) {
        return Size{(std::max)((std::max)(layout.width() + 2.0f * kHorizontalPadding, kMinWidth),
                              fieldWidth),
                    height};
    }
    return Size{width, height};
}

Shape Md3TextBoxVisual::surface(const TextBoxView& view) const {
    if (variantOf(view) == Variant::Bare) {
        return rectShape(view.bounds);
    }
    // 填充式只有上圆角（MD3 filled），描边式四角都圆。
    CornerRadii corners = host_.resolveVisualCorners(
        CornerRadii::uniform(view.theme.cornerRadius(style::ShapeScale::ExtraSmall)));
    if (variantOf(view) == Variant::Filled) {
        corners.bottomLeft = 0.0f;
        corners.bottomRight = 0.0f;
    }
    return rectShape(view.bounds, corners, host_.resolveVisualSmoothing(CornerSmoothing{}));
}

void Md3TextBoxVisual::stateChanged(const TextBoxView& view) {
    if (variantOf(view) == Variant::Bare) {
        return;
    }
    // 两组状态各自独立：只有本组真的变了才重起动画。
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
}

void Md3TextBoxVisual::paint(PaintContext& context, const TextBoxView& view) {
    const Theme& theme = view.theme;
    const Rect bounds = view.bounds;
    const Variant variant = variantOf(view);

    if (variant != Variant::Bare) {
        const Shape background = surface(view);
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
        const style::ColorRole role = indicatorRole(view);
        const Brush restBrush =
            SolidBrush{theme.color(role).withAlpha(view.enabled ? 1.0f : 0.38f)};
        if (variant == Variant::Filled) {
            // 底部激活指示条：静止 1 DIP、聚焦 2 DIP，宽度铺满。
            const float thickness =
                kIndicatorRest + (kIndicatorFocused - kIndicatorRest) * progress;
            const Rect rule{bounds.x, bounds.bottom() - thickness, bounds.width, thickness};
            context.drawShape(rectShape(rule), restBrush);
            if (progress > 0.0f && view.enabled) {
                context.drawShape(rectShape(rule),
                                  SolidBrush{theme.color(style::ColorRole::Primary)
                                                 .withAlpha(progress)});
            }
        } else {
            // 描边式：四周轮廓，宽度与颜色同样按聚焦进度过渡。
            const float thickness =
                kIndicatorRest + (kIndicatorFocused - kIndicatorRest) * progress;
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
                for (const BorderEdge edge : {BorderEdge::Top, BorderEdge::Right,
                                              BorderEdge::Bottom, BorderEdge::Left}) {
                    focused.edge(edge).width = thickness;
                    focused.edge(edge).brush =
                        SolidBrush{theme.color(style::ColorRole::Primary).withAlpha(progress)};
                }
                if (const BorderStyle overlay = host_.resolveVisualBorder(focused);
                    !overlay.isEmpty()) {
                    context.drawBorder(background, overlay);
                }
            }
        }
    }

    const Rect content = contentBox(view);
    if (content.isEmpty()) {
        return;
    }

    const TextLayout& layout = view.layout(content.width, view.placeholderVisible);
    // 多行从顶部开始并跟着纵向滚动，单行垂直居中；不折行时横向跟着滚动偏移。
    const float originY =
        view.multiline ? content.y - view.scrollOffset
                       : content.y + (content.height - layout.height()) * 0.5f;
    const Point origin{content.x - view.horizontalScrollOffset, originY};

    context.pushClip(rectShape(content));
    if (view.selectionLength > 0 && !view.placeholderVisible) {
        const Brush selection = SolidBrush{theme.color(style::ColorRole::Primary).withAlpha(0.24f)};
        for (const Rect& rect : layout.selectionRect(view.selectionStart,
                                                     view.selectionStart + view.selectionLength)) {
            context.drawShape(
                rectShape(Rect{origin.x + rect.x, origin.y + rect.y, rect.width, rect.height}),
                selection);
        }
    }
    context.drawText(layout, origin);
    // 输入法组合串画下划线：与正文同样排版，只是没有写进文本。禁用态不接受输入，
    // 组合串本来也不会出现，这里仍判一次以免将来漏掉。
    if (view.compositionVisible && view.enabled) {
        const Brush underline = SolidBrush{theme.color(style::ColorRole::Primary)};
        for (const Rect& rect :
             layout.selectionRect(view.caret, view.caret + view.compositionLength)) {
            context.drawShape(rectShape(Rect{origin.x + rect.x,
                                             origin.y + rect.y + rect.height - 1.0f,
                                             rect.width,
                                             1.0f}),
                              underline);
        }
    }
    if (view.showCaret) {
        const Rect caretRect = layout.caretRect(view.caret);
        context.drawShape(rectShape(Rect{origin.x + caretRect.x,
                                         origin.y + caretRect.y,
                                         view.caretWidth,
                                         caretRect.height}),
                          theme.brush(style::ColorRole::Primary));
    }
    context.popClip();
    // 多行内容超出时画一条右缘滚动指示：轨道宽度按可见比例，位置按滚动比例。
    if (view.multiline) {
        const float overflow = (std::max)(layout.height() - content.height, 0.0f);
        if (overflow > 0.0f && layout.height() > 0.0f) {
            const float trackHeight = content.height;
            const float thumbHeight =
                (std::max)(trackHeight * (content.height / layout.height()), 8.0f);
            const float travel = trackHeight - thumbHeight;
            const float t = std::clamp(view.scrollOffset / overflow, 0.0f, 1.0f);
            const float thumbY = content.y + travel * t;
            context.drawShape(rectShape(Rect{content.right() - 3.0f, thumbY, 3.0f, thumbHeight},
                                        CornerRadii::uniform(1.5f)),
                              SolidBrush{theme.color(style::ColorRole::OnSurfaceVariant)
                                             .withAlpha(0.38f)});
        }
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<TextBoxVisual> createTextBoxVisual(VisualHost& host) {
    return std::make_unique<md3::Md3TextBoxVisual>(host);
}

} // namespace jewel::style
