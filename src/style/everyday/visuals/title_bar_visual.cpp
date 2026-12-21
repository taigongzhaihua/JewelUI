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
// Surface 背景、底部弱分隔线；普通窗口按钮 hover/pressed 中性状态层；关闭按钮 hover
// 使用 Error / OnError，pressed 更强状态。
constexpr float kHeight = 40.0f;
constexpr float kButtonWidth = 46.0f;
constexpr float kTitleStart = 12.0f;
constexpr float kIconSize = 16.0f;
constexpr float kButtonIcon = 16.0f;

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
    const float natural = kTitleStart + titleWidth + 8.0f +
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
    const bool hovered = view.hovered != TitleBarButton::None;
    const bool pressed = view.pressed != TitleBarButton::None;
    feedback_.stateChanged(view.theme, view.enabled, hovered, pressed, false);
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
    context.drawShape(rectShape(bounds), theme.brush(ColorRole::Surface));
    const Color divider = theme.color(ColorRole::OutlineVariant);
    context.drawShape(rectShape(Rect{bounds.x, bounds.bottom() - detail::kStroke, bounds.width,
                                     detail::kStroke}),
                      SolidBrush{divider});
    const float buttonsWidth =
        (view.showMinimize ? kButtonWidth : 0.0f) + (view.showMaximize ? kButtonWidth : 0.0f) +
        (view.showClose ? kButtonWidth : 0.0f);
    const float titleWidth =
        (std::max)(bounds.width - kTitleStart - buttonsWidth - 8.0f, 0.0f);
    if (titleWidth > 0.0f && !view.title.empty()) {
        const TextLayout title = layoutTitle(view, titleWidth);
        context.drawText(title,
                         Point{bounds.x + kTitleStart,
                               bounds.y + (bounds.height - title.height()) * 0.5f},
                         SolidBrush{titleColor(view)});
    }
    const auto paintButton = [&](TitleBarButton button, const SvgDocument& icon) {
        const Rect box = buttonBounds(view, button);
        if (box.isEmpty()) {
            return;
        }
        const bool hot = view.hovered == button || view.pressed == button;
        const bool isClose = button == TitleBarButton::Close;
        const Color normalGlyph = theme.color(ColorRole::OnSurface);
        if (hot && view.enabled) {
            if (isClose) {
                context.drawShape(rectShape(box),
                                  SolidBrush{theme.color(ColorRole::Error)});
            } else {
                const float alpha = view.pressed == button
                                        ? (detail::isDark(theme) ? detail::kPressAlphaDark
                                                                 : detail::kPressAlphaLight)
                                        : (detail::isDark(theme) ? detail::kHoverAlphaDark
                                                                 : detail::kHoverAlphaLight);
                context.drawShape(rectShape(box), SolidBrush{normalGlyph.withAlpha(alpha)});
            }
        }
        const Color tint = !view.enabled
                               ? detail::disabledText(theme)
                               : (isClose && hot ? theme.color(ColorRole::OnError)
                                                 : normalGlyph);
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
