#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

#include "interaction_feedback.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 设计包没有定义标题栏，这里按 MD3 的触控尺寸与表面令牌给出一套窗口外壳：
// 高 48 DIP、SurfaceContainer 底、1 DIP OutlineVariant 分隔线、TitleMedium 标题；
// 系统按钮 46×48、图标 16 DIP，关闭按钮悬停用 Error/OnError 报错配色。
constexpr float kHeight = 48.0f;
constexpr float kButtonWidth = 46.0f;
constexpr float kIconSize = 16.0f;
constexpr float kIconGap = 8.0f;
constexpr float kTitlePaddingStart = 16.0f;
constexpr float kTitlePaddingEnd = 8.0f;
constexpr float kDividerHeight = 1.0f;
// 禁用内容的不透明度，与按钮/FAB 的禁用内容一致。
constexpr float kDisabledContentAlpha = 0.38f;

Color mixColor(const Color& from, const Color& to, float t) {
    const float clamped = std::clamp(t, 0.0f, 1.0f);
    return Color{from.r + (to.r - from.r) * clamped,
                 from.g + (to.g - from.g) * clamped,
                 from.b + (to.b - from.b) * clamped,
                 from.a + (to.a - from.a) * clamped};
}

int visibleButtonCount(const TitleBarView& view) noexcept {
    int count = 0;
    if (view.showMinimize) {
        ++count;
    }
    if (view.showMaximize) {
        ++count;
    }
    if (view.showClose) {
        ++count;
    }
    return count;
}

bool isShown(const TitleBarView& view, TitleBarButton button) noexcept {
    switch (button) {
    case TitleBarButton::Minimize:
        return view.showMinimize;
    case TitleBarButton::Maximize:
        return view.showMaximize;
    case TitleBarButton::Close:
        return view.showClose;
    case TitleBarButton::None:
        return false;
    }
    return false;
}

} // namespace

class Md3TitleBarVisual final : public TitleBarVisual {
public:
    explicit Md3TitleBarVisual(VisualHost& host)
        : host_(host),
          pointer_(host),
          closeHover_(host.createAnimatedValue(0.0f)) {}

    Size measure(const TitleBarView& view, Size available) override;
    Rect buttonBounds(const TitleBarView& view, TitleBarButton button) const override;
    TitleBarButton buttonAt(const TitleBarView& view, Point point) const override;
    void stateChanged(const TitleBarView& view) override;
    void pressed(const TitleBarView& view, Point position) override;
    void released(const TitleBarView& view) override;
    void paint(PaintContext& context, const TitleBarView& view) override;

private:
    TextLayout layoutText(const TitleBarView& view, float width) const;
    Brush titleBrush(const TitleBarView& view) const;
    Color resolvedColor(const TitleBarView& view, ColorRole role) const;
    void paintIcon(PaintContext& context, const Rect& box, const SvgDocument& document,
                   const Color& tint) const;

    VisualHost& host_;
    InteractionFeedback pointer_;
    anim::AnimatedValue<float> closeHover_;
    bool closeHot_ = false;
    TitleBarButton rippleTarget_ = TitleBarButton::None;
};

TextLayout Md3TitleBarVisual::layoutText(const TitleBarView& view, float width) const {
    const TypeStyle& type = view.theme.typography(TypeScale::TitleMedium);
    TextStyle style;
    style.font = host_.resolveVisualFont(type.font);
    style.lineHeight = type.lineHeight;
    style.letterSpacing = type.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.maxLines = 1;
    style.trimming = TextTrimming::CharacterEllipsis;
    style.foreground = titleBrush(view);
    return TextLayout::create(view.title, style, width, view.dpiScale);
}

Brush Md3TitleBarVisual::titleBrush(const TitleBarView& view) const {
    return host_.resolveVisualForeground(view.theme.brush(ColorRole::OnSurface));
}

Color Md3TitleBarVisual::resolvedColor(const TitleBarView& view, ColorRole role) const {
    const Brush brush = host_.resolveVisualForeground(view.theme.brush(role));
    if (const std::optional<Color> flat = brush.flatColor()) {
        return *flat;
    }
    return view.theme.color(role);
}

Size Md3TitleBarVisual::measure(const TitleBarView& view, Size available) {
    const float titleWidth = view.title.empty() ? 0.0f : layoutText(view, 0.0f).width();
    const float iconWidth = view.icon.isEmpty() ? 0.0f
                                                : kIconSize + (view.title.empty() ? 0.0f : kIconGap);
    const float buttons = static_cast<float>(visibleButtonCount(view)) * kButtonWidth;
    const float natural =
        kTitlePaddingStart + iconWidth + titleWidth + kTitlePaddingEnd + buttons;
    const float width =
        std::isfinite(available.width) ? (std::min)(natural, (std::max)(available.width, 0.0f))
                                       : natural;
    return Size{width, kHeight};
}

Rect Md3TitleBarVisual::buttonBounds(const TitleBarView& view, TitleBarButton button) const {
    if (!isShown(view, button)) {
        return Rect{};
    }
    const Rect& bounds = view.bounds;
    float right = bounds.x + bounds.width;
    Rect close{};
    Rect maximize{};
    Rect minimize{};
    if (view.showClose) {
        right -= kButtonWidth;
        close = Rect{right, bounds.y, kButtonWidth, bounds.height};
    }
    if (view.showMaximize) {
        right -= kButtonWidth;
        maximize = Rect{right, bounds.y, kButtonWidth, bounds.height};
    }
    if (view.showMinimize) {
        right -= kButtonWidth;
        minimize = Rect{right, bounds.y, kButtonWidth, bounds.height};
    }
    switch (button) {
    case TitleBarButton::Minimize:
        return minimize;
    case TitleBarButton::Maximize:
        return maximize;
    case TitleBarButton::Close:
        return close;
    case TitleBarButton::None:
        return Rect{};
    }
    return Rect{};
}

TitleBarButton Md3TitleBarVisual::buttonAt(const TitleBarView& view, Point point) const {
    for (const TitleBarButton button :
         {TitleBarButton::Close, TitleBarButton::Maximize, TitleBarButton::Minimize}) {
        const Rect rect = buttonBounds(view, button);
        if (rect.width > 0.0f && rect.height > 0.0f && rect.contains(point)) {
            return button;
        }
    }
    return TitleBarButton::None;
}

void Md3TitleBarVisual::stateChanged(const TitleBarView& view) {
    const TitleBarButton hovered = view.enabled ? view.hovered : TitleBarButton::None;
    const TitleBarButton pressed = view.enabled ? view.pressed : TitleBarButton::None;
    const bool closeHot =
        hovered == TitleBarButton::Close || pressed == TitleBarButton::Close;
    pointer_.stateChanged(view.theme, hovered != TitleBarButton::None &&
                                           hovered != TitleBarButton::Close,
                          pressed != TitleBarButton::None &&
                              pressed != TitleBarButton::Close,
                          false);
    if (closeHot != closeHot_) {
        closeHot_ = closeHot;
        const MotionToken token = closeHot ? MotionToken::StandardDecelerate
                                           : MotionToken::StandardAccelerate;
        const detail::AnimMotion motion = detail::motionOf(view.theme, token);
        host_.animateVisual(anim::tween(closeHover_, closeHot ? 1.0f : 0.0f, motion.duration,
                                        motion.easing));
    }
}

void Md3TitleBarVisual::pressed(const TitleBarView& view, Point position) {
    if (!view.enabled || view.pressed == TitleBarButton::None ||
        view.pressed == TitleBarButton::Close) {
        return;
    }
    rippleTarget_ = view.pressed;
    pointer_.pressed(position);
}

void Md3TitleBarVisual::released(const TitleBarView& view) {
    (void)view;
    pointer_.released();
}

void Md3TitleBarVisual::paintIcon(PaintContext& context,
                                  const Rect& box,
                                  const SvgDocument& document,
                                  const Color& tint) const {
    if (document.isEmpty()) {
        return;
    }
    const float size = (std::min)(kIconSize, (std::min)(box.width, box.height));
    if (!(size > 0.0f)) {
        return;
    }
    const Rect target{box.x + (box.width - size) * 0.5f, box.y + (box.height - size) * 0.5f,
                      size, size};
    const Transform2D transform =
        document.placement(Size{size, size}, SvgAspectRatio{SvgAlign::MidMid, false})
            .then(Transform2D::translation(Point{target.x, target.y}));
    for (const SvgShape& shape : document.toShapes(SvgPalette{.currentColor = tint})) {
        const SvgShape placed = shape.transformed(transform);
        if (placed.shape.isEmpty()) {
            continue;
        }
        if (!placed.clip.isEmpty()) {
            context.pushClip(placed.clip);
        }
        context.drawShape(placed.shape, placed.fill, placed.stroke);
        if (!placed.clip.isEmpty()) {
            context.popClip();
        }
    }
}

void Md3TitleBarVisual::paint(PaintContext& context, const TitleBarView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Shape bar = rectShape(bounds);
    const Brush container =
        host_.resolveVisualBackground(view.theme.brush(ColorRole::SurfaceContainer));
    if (!container.isNone()) {
        context.drawShape(bar, container);
    }
    const float dividerHeight = (std::min)(kDividerHeight, bounds.height);
    if (dividerHeight > 0.0f) {
        context.drawShape(
            rectShape(Rect{bounds.x, bounds.y + bounds.height - dividerHeight, bounds.width,
                           dividerHeight}),
            view.theme.brush(ColorRole::OutlineVariant));
    }

    if (!view.enabled) {
        context.pushLayer(kDisabledContentAlpha);
    }

    const float buttons =
        static_cast<float>(visibleButtonCount(view)) * kButtonWidth;
    const bool hasIcon = !view.icon.isEmpty();
    const float titleX = bounds.x + kTitlePaddingStart + (hasIcon ? kIconSize + kIconGap : 0.0f);
    if (hasIcon) {
        const Rect iconBox{bounds.x + kTitlePaddingStart,
                           bounds.y + (bounds.height - kIconSize) * 0.5f, kIconSize, kIconSize};
        paintIcon(context, iconBox, view.icon, resolvedColor(view, ColorRole::Primary));
    }
    const float titleWidth =
        (std::max)(bounds.x + bounds.width - buttons - kTitlePaddingEnd - titleX, 0.0f);
    if (!view.title.empty() && titleWidth > 0.0f) {
        const TextLayout label = layoutText(view, titleWidth);
        const Rect titleRect{titleX, bounds.y + (std::max)((bounds.height - label.height()) * 0.5f, 0.0f),
                             titleWidth, label.height()};
        context.pushClip(titleRect);
        context.drawText(label, Point{titleRect.x, titleRect.y});
        context.popClip();
    }

    const Color normalGlyph = resolvedColor(view, ColorRole::OnSurface);
    const Color closeGlyph = resolvedColor(view, ColorRole::OnError);
    const Color closeFill = view.theme.color(ColorRole::Error);
    const Color hoverTint = normalGlyph;
    const float closeProgress = std::clamp(closeHover_.get(), 0.0f, 1.0f);

    for (const TitleBarButton button :
         {TitleBarButton::Minimize, TitleBarButton::Maximize, TitleBarButton::Close}) {
        const Rect rect = buttonBounds(view, button);
        if (!(rect.width > 0.0f) || !(rect.height > 0.0f)) {
            continue;
        }
        const Shape shape = rectShape(rect);
        if (button == TitleBarButton::Close) {
            if (closeProgress > 0.0f) {
                context.drawShape(shape, SolidBrush{closeFill.withAlpha(closeProgress)});
            }
            const Color glyph = mixColor(normalGlyph, closeGlyph, closeProgress);
            paintIcon(context, rect, standardIcon<StandardIcon::Close>(), glyph);
            continue;
        }
        if (view.enabled && view.hovered == button) {
            pointer_.paintStateLayers(context, shape, hoverTint);
        }
        if (rippleTarget_ == button) {
            pointer_.paintRipple(context, shape, rect, hoverTint);
        }
        if (button == TitleBarButton::Minimize) {
            paintIcon(context, rect, standardIcon<StandardIcon::Minimize>(), normalGlyph);
        } else if (view.maximized) {
            paintIcon(context, rect, standardIcon<StandardIcon::Restore>(), normalGlyph);
        } else {
            paintIcon(context, rect, standardIcon<StandardIcon::Maximize>(), normalGlyph);
        }
    }

    if (!view.enabled) {
        context.popLayer();
    }
}

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<TitleBarVisual> createTitleBarVisual(VisualHost& host) {
    return std::make_unique<md3::Md3TitleBarVisual>(host);
}

} // namespace jewel::style
