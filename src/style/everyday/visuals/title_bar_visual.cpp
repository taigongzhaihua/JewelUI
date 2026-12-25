#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 标题栏（设计 10 §7.5）：高 40、图标 16、左距 12，标题 13/20、字重 500，
// 与内容区共用 Surface 背景且不画底部分隔线。窗口按钮保留 46×40 命中区，视觉为
// 36×28 圆角胶囊：普通按钮悬停叠中性柔色，关闭按钮悬停叠淡 Error 色与 Error 图标。
constexpr float kHeight = 40.0f;
constexpr float kButtonWidth = 46.0f;
constexpr float kTitleStart = 12.0f;
constexpr float kIconSize = 16.0f;
constexpr float kIconGap = 8.0f;
constexpr float kButtonIcon = 16.0f;
constexpr float kPillInsetX = 5.0f;
constexpr float kPillHeight = 28.0f;
constexpr float kPillRadius = 8.0f;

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

class EverydayTitleBarVisual final : public TitleBarVisual {
public:
    explicit EverydayTitleBarVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const TitleBarView& view, Size available) override;
    Rect buttonBounds(const TitleBarView& view, TitleBarButton button) const override;
    TitleBarButton buttonAt(const TitleBarView& view, Point point) const override;
    void stateChanged(const TitleBarView& view) override;
    void pressed(const TitleBarView& view, Point position) override;
    void released(const TitleBarView& view) override;
    void paint(PaintContext& context, const TitleBarView& view) override;

private:
    TextLayout layoutTitle(const TitleBarView& view, float width) const;
    Color titleColor(const TitleBarView& view) const;
    void paintIcon(PaintContext& context,
                   const Rect& box,
                   const SvgDocument& document,
                   Color tint) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
    TitleBarButton hotButton_ = TitleBarButton::None;
};

TextLayout EverydayTitleBarVisual::layoutTitle(const TitleBarView& view, float width) const {
    TextStyle style;
    style.font = host_.resolveVisualFont(Font::systemUI(13.0f).withWeight(FontWeight::Medium));
    style.lineHeight = 20.0f / 13.0f;
    style.letterSpacing = 0.0f;
    style.wrapping = TextWrapping::NoWrap;
    style.maxLines = 1;
    style.trimming = TextTrimming::CharacterEllipsis;
    style.foreground = SolidBrush{titleColor(view)};
    return TextLayout::create(view.title, style, width, view.dpiScale);
}

Color EverydayTitleBarVisual::titleColor(const TitleBarView& view) const {
    if (!view.enabled) {
        return detail::disabledText(view.theme);
    }
    return detail::flatOr(host_.resolveVisualForeground(view.theme.brush(ColorRole::OnSurface)),
                          view.theme.color(ColorRole::OnSurface));
}

void EverydayTitleBarVisual::paintIcon(PaintContext& context,
                                       const Rect& box,
                                       const SvgDocument& document,
                                       Color tint) const {
    if (document.isEmpty()) {
        return;
    }
    const float actual = (std::min)(kButtonIcon, (std::min)(box.width, box.height));
    if (!(actual > 0.0f)) {
        return;
    }
    const Rect target{box.x + (box.width - actual) * 0.5f, box.y + (box.height - actual) * 0.5f,
                      actual, actual};
    const Transform2D transform =
        document.placement(Size{actual, actual}, SvgAspectRatio{SvgAlign::MidMid, false})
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

Size EverydayTitleBarVisual::measure(const TitleBarView& view, Size available) {
    int buttons = 0;
    if (view.showMinimize) {
        ++buttons;
    }
    if (view.showMaximize) {
        ++buttons;
    }
    if (view.showClose) {
        ++buttons;
    }
    const float titleWidth = view.title.empty() ? 0.0f : layoutTitle(view, 0.0f).width();
    const float iconWidth = view.icon.isEmpty() ? 0.0f
                                                : kIconSize + (view.title.empty() ? 0.0f : kIconGap);
    const float natural = kTitleStart + iconWidth + titleWidth + 8.0f +
                          static_cast<float>(buttons) * kButtonWidth;
    const float width =
        std::isfinite(available.width) ? (std::min)(natural, (std::max)(available.width, 0.0f))
                                       : natural;
    return Size{width, kHeight};
}

Rect EverydayTitleBarVisual::buttonBounds(const TitleBarView& view,
                                          TitleBarButton button) const {
    if (!isShown(view, button)) {
        return Rect{};
    }
    const Rect& bounds = view.bounds;
    const float right = bounds.right();
    Rect close{};
    Rect maximize{};
    Rect minimize{};
    if (view.showClose) {
        close = Rect{right - kButtonWidth, bounds.y, kButtonWidth, bounds.height};
    }
    const float afterClose = view.showClose ? close.x : right;
    if (view.showMaximize) {
        maximize = Rect{afterClose - kButtonWidth, bounds.y, kButtonWidth, bounds.height};
    }
    const float afterMax = view.showMaximize ? maximize.x : afterClose;
    if (view.showMinimize) {
        minimize = Rect{afterMax - kButtonWidth, bounds.y, kButtonWidth, bounds.height};
    }
    switch (button) {
    case TitleBarButton::Close:
        return close;
    case TitleBarButton::Maximize:
        return maximize;
    case TitleBarButton::Minimize:
        return minimize;
    case TitleBarButton::None:
        break;
    }
    return Rect{};
}

TitleBarButton EverydayTitleBarVisual::buttonAt(const TitleBarView& view, Point point) const {
    for (const TitleBarButton button :
         {TitleBarButton::Close, TitleBarButton::Maximize, TitleBarButton::Minimize}) {
        const Rect box = buttonBounds(view, button);
        if (box.width > 0.0f && box.height > 0.0f && box.contains(point)) {
            return button;
        }
    }
    return TitleBarButton::None;
}

void EverydayTitleBarVisual::stateChanged(const TitleBarView& view) {
    const TitleBarButton hovered =
        view.enabled ? view.hovered : TitleBarButton::None;
    const TitleBarButton pressed =
        view.enabled ? view.pressed : TitleBarButton::None;
    if (pressed != TitleBarButton::None) {
        hotButton_ = pressed;
    } else if (hovered != TitleBarButton::None) {
        hotButton_ = hovered;
    }
    if (!view.enabled) {
        hotButton_ = TitleBarButton::None;
    }
    feedback_.stateChanged(view.theme, view.enabled, hovered != TitleBarButton::None,
                           pressed != TitleBarButton::None, false);
}

void EverydayTitleBarVisual::pressed(const TitleBarView& view, Point position) {
    feedback_.pressed(view.theme, position);
}

void EverydayTitleBarVisual::released(const TitleBarView& view) {
    feedback_.released(view.theme);
}

void EverydayTitleBarVisual::paint(PaintContext& context, const TitleBarView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    // 标题栏保持透明，直接透出窗口背景，不绘制独立表面。
    const bool hasIcon = !view.icon.isEmpty();
    const float iconBoxX = bounds.x + kTitleStart;
    const float titleStart = kTitleStart + (hasIcon ? kIconSize + kIconGap : 0.0f);
    if (hasIcon) {
        const Rect iconBox{iconBoxX, bounds.y + (bounds.height - kIconSize) * 0.5f, kIconSize,
                           kIconSize};
        const Color iconTint = view.enabled ? theme.color(ColorRole::Primary)
                                            : detail::disabledText(theme);
        paintIcon(context, iconBox, view.icon, iconTint);
    }
    const float buttonsWidth =
        (view.showMinimize ? kButtonWidth : 0.0f) + (view.showMaximize ? kButtonWidth : 0.0f) +
        (view.showClose ? kButtonWidth : 0.0f);
    const float titleWidth =
        (std::max)(bounds.width - titleStart - buttonsWidth - 8.0f, 0.0f);
    if (titleWidth > 0.0f && !view.title.empty()) {
        const TextLayout title = layoutTitle(view, titleWidth);
        context.drawText(title,
                         Point{bounds.x + titleStart,
                               bounds.y + (bounds.height - title.height()) * 0.5f},
                         SolidBrush{titleColor(view)});
    }
    const float hover = std::clamp(feedback_.hoverProgress(), 0.0f, 1.0f);
    const float press = std::clamp(feedback_.pressProgress(), 0.0f, 1.0f);
    const bool hotVisible =
        view.enabled && hotButton_ != TitleBarButton::None &&
        (hover > 0.001f || press > 0.001f || view.hovered == hotButton_ ||
         view.pressed == hotButton_);
    const auto paintButton = [&](TitleBarButton button, const SvgDocument& icon) {
        const Rect box = buttonBounds(view, button);
        if (box.isEmpty()) {
            return;
        }
        const bool isClose = button == TitleBarButton::Close;
        const bool hot = hotVisible && button == hotButton_;
        const Color normalGlyph = theme.color(ColorRole::OnSurface);
        const Rect pill{box.x + kPillInsetX, box.y + (box.height - kPillHeight) * 0.5f,
                        box.width - 2.0f * kPillInsetX, kPillHeight};
        const Shape pillShape = detail::roundedRect(host_, pill, kPillRadius);
        if (hot) {
            if (detail::isHighContrast(theme)) {
                feedback_.paintStateLayers(
                    context, theme, pillShape,
                    isClose ? detail::dangerSubtleFeedback(theme)
                            : detail::neutralFeedback(theme));
            } else if (isClose) {
                const float alpha =
                    std::clamp((detail::isDark(theme) ? 0.16f : 0.10f) * hover +
                                   (detail::isDark(theme) ? 0.08f : 0.06f) * press,
                               0.0f, 0.28f);
                context.drawShape(pillShape, SolidBrush{theme.color(ColorRole::Error).withAlpha(alpha)});
            } else {
                const float alpha =
                    std::clamp((detail::isDark(theme) ? 0.09f : 0.055f) * hover +
                                   (detail::isDark(theme) ? 0.06f : 0.04f) * press,
                               0.0f, 0.20f);
                context.drawShape(pillShape,
                                  SolidBrush{theme.color(ColorRole::OnSurface).withAlpha(alpha)});
            }
        }
        Color tint = !view.enabled ? detail::disabledText(theme) : normalGlyph;
        if (hot) {
            if (detail::isHighContrast(theme)) {
                const detail::FeedbackColors colors =
                    isClose ? detail::dangerSubtleFeedback(theme)
                            : detail::neutralFeedback(theme);
                tint = detail::stateContentColor(theme, view.pressed == button, colors, normalGlyph);
                if (isClose && view.pressed != button) {
                    tint = theme.color(ColorRole::Error);
                }
            } else if (isClose) {
                const float active = std::clamp((std::max)(hover, press), 0.0f, 1.0f);
                tint = detail::mixColor(normalGlyph, theme.color(ColorRole::Error), active);
            }
        }
        paintIcon(context, box, icon, tint);
    };
    paintButton(TitleBarButton::Minimize, standardIcon<StandardIcon::Minimize>());
    if (view.maximized) {
        paintButton(TitleBarButton::Maximize, standardIcon<StandardIcon::Restore>());
    } else {
        paintButton(TitleBarButton::Maximize, standardIcon<StandardIcon::Maximize>());
    }
    paintButton(TitleBarButton::Close, standardIcon<StandardIcon::Close>());
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<TitleBarVisual> createTitleBarVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayTitleBarVisual>(host);
}

} // namespace jewel::style
