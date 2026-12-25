#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday Snackbar（设计 10 §7.3）：InverseSurface / InverseOnSurface，操作色
// InversePrimary，圆角 8，内距水平 16、垂直 12，Level3 阴影；进入 150ms 淡入并可上移至
// 多 8 DIP，退出 100ms 淡出；外观只读 `reveal`，动画由控件驱动。
constexpr float kScreenMargin = 16.0f;
constexpr float kBottomOffset = 16.0f;
constexpr float kMinWidth = 288.0f;
constexpr float kMaxWidth = 600.0f;
constexpr float kPaddingX = 16.0f;
constexpr float kPaddingY = 12.0f;
constexpr float kActionHeight = 28.0f;
constexpr float kActionPaddingX = 10.0f;
constexpr float kActionGap = 8.0f;
constexpr float kGapBetweenTextAndAction = 16.0f;
constexpr float kCloseSize = 28.0f;
constexpr float kCloseIcon = 14.0f;
constexpr float kRevealOffset = 8.0f;
constexpr float kRadius = 8.0f;

struct SnackbarLayout {
    Rect card;
    Rect label;
    Rect action;
    Rect close;
    bool hasText = false;
    bool hasAction = false;
    bool hasClose = false;
};

class EverydaySnackbarVisual final : public SnackbarVisual {
public:
    explicit EverydaySnackbarVisual(VisualHost& host) : host_(host) {}

    Size measure(const SnackbarView& view, Size available) override;
    Rect cardBounds(const SnackbarView& view) const override;
    Rect targetBounds(const SnackbarView& view, std::size_t target) const override;
    std::size_t targetAt(const SnackbarView& view, Point point) const override;
    Shape surface(const SnackbarView& view) const override;
    void stateChanged(const SnackbarView& view) override;
    void pressed(const SnackbarView& view, Point position) override;
    void released(const SnackbarView& view) override;
    void paint(PaintContext& context, const SnackbarView& view) override;

private:
    SnackbarLayout layout(const SnackbarView& view) const;
    TextLayout layoutText(const SnackbarView& view,
                          std::string_view text,
                          TypeScale scale,
                          float width,
                          Color color,
                          TextWrapping wrapping) const;
    float actionWidth(const SnackbarView& view) const;
    void paintIcon(PaintContext& context,
                   const Rect& box,
                   const SvgDocument& document,
                   Color tint,
                   float size) const;

    VisualHost& host_;
};

TextLayout EverydaySnackbarVisual::layoutText(const SnackbarView& view,
                                              std::string_view text,
                                              TypeScale scale,
                                              float width,
                                              Color color,
                                              TextWrapping wrapping) const {
    TextStyle style = detail::textStyle(host_, view.theme, scale, SolidBrush{color});
    style.wrapping = wrapping;
    style.maxLines = 2;
    style.trimming = TextTrimming::CharacterEllipsis;
    return TextLayout::create(text, style, width, view.dpiScale);
}

float EverydaySnackbarVisual::actionWidth(const SnackbarView& view) const {
    if (view.action.empty()) {
        return 0.0f;
    }
    const float ink = layoutText(view, view.action, TypeScale::LabelLarge, 0.0f,
                                 view.theme.color(ColorRole::InversePrimary),
                                 TextWrapping::NoWrap)
                          .width();
    return (std::max)(ink + 2.0f * kActionPaddingX, 48.0f);
}

SnackbarLayout EverydaySnackbarVisual::layout(const SnackbarView& view) const {
    SnackbarLayout out;
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return out;
    }
    const float maxWidth = (std::max)(
        (std::min)(kMaxWidth, bounds.width - 2.0f * kScreenMargin), 0.0f);
    const float minWidth = (std::min)(kMinWidth, maxWidth);
    const Color textColor = view.theme.color(ColorRole::InverseOnSurface);
    const float textNatural =
        view.text.empty()
            ? 0.0f
            : layoutText(view, view.text, TypeScale::BodyMedium, 0.0f, textColor,
                         TextWrapping::NoWrap)
                  .width();
    const float action = actionWidth(view);
    const float close = view.closeIcon ? kCloseSize + kActionGap : 0.0f;
    const float actionArea = action > 0.0f ? action + kActionGap : 0.0f;
    const float natural =
        textNatural + (textNatural > 0.0f ? kGapBetweenTextAndAction : 0.0f) + actionArea + close +
        2.0f * kPaddingX;
    const float cardWidth = (std::max)(minWidth, (std::min)(natural, maxWidth));
    const float innerWidth = (std::max)(cardWidth - 2.0f * kPaddingX - actionArea - close, 0.0f);
    const TextLayout label =
        view.text.empty()
            ? TextLayout{}
            : layoutText(view, view.text, TypeScale::BodyMedium, innerWidth, textColor,
                         TextWrapping::Wrap);
    const float contentHeight =
        (std::max)({label.height(), action > 0.0f ? kActionHeight : 0.0f,
                    view.closeIcon ? kCloseSize : 0.0f});
    const float cardHeight = contentHeight + 2.0f * kPaddingY;
    const float reveal = std::clamp(view.reveal, 0.0f, 1.0f);
    const float offsetY = (1.0f - reveal) * kRevealOffset;
    out.card = Rect{bounds.x + (bounds.width - cardWidth) * 0.5f,
                    bounds.bottom() - kBottomOffset - cardHeight + offsetY, cardWidth,
                    cardHeight};
    float right = out.card.right() - kPaddingX;
    if (view.closeIcon) {
        out.close = Rect{right - kCloseSize, out.card.y + (cardHeight - kCloseSize) * 0.5f,
                         kCloseSize, kCloseSize};
        out.hasClose = true;
        right = out.close.x - kActionGap;
    }
    if (action > 0.0f) {
        out.action = Rect{right - action, out.card.y + (cardHeight - kActionHeight) * 0.5f,
                          action, kActionHeight};
        out.hasAction = true;
        right = out.action.x - kActionGap;
    }
    if (!view.text.empty() && innerWidth > 0.0f) {
        out.label = Rect{out.card.x + kPaddingX,
                         out.card.y + (cardHeight - label.height()) * 0.5f, innerWidth,
                         label.height()};
        out.hasText = true;
    }
    return out;
}

Size EverydaySnackbarVisual::measure(const SnackbarView& view, Size available) {
    const SnackbarLayout out = layout(view);
    if (out.card.isEmpty()) {
        return Size{};
    }
    Size desired{out.card.width, out.card.height};
    if (std::isfinite(available.width)) {
        desired.width = (std::min)(desired.width, available.width);
    }
    if (std::isfinite(available.height)) {
        desired.height = (std::min)(desired.height, available.height);
    }
    return desired;
}

Rect EverydaySnackbarVisual::cardBounds(const SnackbarView& view) const {
    return layout(view).card;
}

Rect EverydaySnackbarVisual::targetBounds(const SnackbarView& view,
                                          std::size_t target) const {
    const SnackbarLayout out = layout(view);
    if (target == SnackbarView::kAction && out.hasAction) {
        return out.action;
    }
    if (target == SnackbarView::kClose && out.hasClose) {
        return out.close;
    }
    return Rect{};
}

std::size_t EverydaySnackbarVisual::targetAt(const SnackbarView& view, Point point) const {
    const SnackbarLayout out = layout(view);
    if (out.hasAction && out.action.contains(point)) {
        return SnackbarView::kAction;
    }
    if (out.hasClose && out.close.contains(point)) {
        return SnackbarView::kClose;
    }
    return SnackbarView::kNoAction;
}

Shape EverydaySnackbarVisual::surface(const SnackbarView& view) const {
    return detail::roundedRect(host_, view.theme, cardBounds(view), kRadius);
}

void EverydaySnackbarVisual::stateChanged(const SnackbarView& view) {
    (void)view;
}

void EverydaySnackbarVisual::pressed(const SnackbarView& view, Point position) {
    (void)view;
    (void)position;
}

void EverydaySnackbarVisual::released(const SnackbarView& view) {
    (void)view;
}

void EverydaySnackbarVisual::paintIcon(PaintContext& context,
                                       const Rect& box,
                                       const SvgDocument& document,
                                       Color tint,
                                       float size) const {
    if (document.isEmpty()) {
        return;
    }
    const float actual = (std::min)(size, (std::min)(box.width, box.height));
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

void EverydaySnackbarVisual::paint(PaintContext& context, const SnackbarView& view) {
    const SnackbarLayout out = layout(view);
    const float reveal = std::clamp(view.reveal, 0.0f, 1.0f);
    if (out.card.isEmpty() || !(reveal > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    const Shape card = surface(view);
    if (reveal < 1.0f) {
        context.pushLayer(reveal);
    }
    detail::paintElevatedShadow(context, host_, theme, card, ElevationLevel::Level3);
    detail::paintFloatingSurface(context, host_, theme, card, ColorRole::InverseSurface);
    const Color borderColor = detail::isHighContrast(theme)
                                  ? theme.color(ColorRole::Outline)
                                  : detail::mixColor(theme.color(ColorRole::InverseOnSurface),
                                                     theme.color(ColorRole::InverseSurface), 0.72f);
    BorderStyle border = detail::uniformBorder(borderColor, detail::kStroke);
    if (const BorderStyle resolved = host_.resolveVisualBorder(border); !resolved.isEmpty()) {
        context.drawBorder(card, resolved);
    }
    if (out.hasText) {
        const TextLayout label = layoutText(view, view.text, TypeScale::BodyMedium,
                                            out.label.width,
                                            theme.color(ColorRole::InverseOnSurface),
                                            TextWrapping::Wrap);
        context.drawText(label, Point{out.label.x, out.label.y},
                         SolidBrush{theme.color(ColorRole::InverseOnSurface)});
    }
    if (out.hasAction) {
        const Shape actionShape = detail::roundedRect(host_, theme, out.action, 6.0f);
        if (view.hovered == SnackbarView::kAction || view.pressed == SnackbarView::kAction) {
            const float alpha = view.pressed == SnackbarView::kAction
                                    ? (detail::isDark(theme) ? detail::kPressAlphaDark
                                                             : detail::kPressAlphaLight)
                                    : (detail::isDark(theme) ? detail::kHoverAlphaDark
                                                             : detail::kHoverAlphaLight);
            context.drawShape(actionShape,
                              SolidBrush{theme.color(ColorRole::InverseOnSurface).withAlpha(alpha)});
        }
        const Color actionColor = theme.color(ColorRole::InversePrimary);
        const TextLayout natural = layoutText(view, view.action, TypeScale::LabelLarge, 0.0f,
                                              actionColor, TextWrapping::NoWrap);
        const float innerWidth = (std::max)(out.action.width - 2.0f * kActionPaddingX, 0.0f);
        const float inkWidth = (std::min)(natural.width(), innerWidth);
        const TextLayout label = layoutText(view, view.action, TypeScale::LabelLarge, innerWidth,
                                            actionColor, TextWrapping::NoWrap);
        context.drawText(label,
                         Point{out.action.x + kActionPaddingX + (innerWidth - inkWidth) * 0.5f,
                               out.action.y + (out.action.height - label.height()) * 0.5f},
                         SolidBrush{actionColor});
        if (view.focused && view.active == SnackbarView::kAction) {
            StrokeStyle ring;
            ring.width = detail::kFocusWidth;
            ring.offset = detail::kFocusGap + detail::kFocusWidth * 0.5f;
            ring.brush = SolidBrush{theme.color(ColorRole::InversePrimary)};
            context.drawShape(actionShape, Brush::none(), ring);
        }
    }
    if (out.hasClose) {
        const Shape closeShape =
            detail::roundedRect(host_, theme, out.close, kCloseSize * 0.5f);
        if (view.hovered == SnackbarView::kClose || view.pressed == SnackbarView::kClose) {
            const float alpha = view.pressed == SnackbarView::kClose
                                    ? (detail::isDark(theme) ? detail::kPressAlphaDark
                                                             : detail::kPressAlphaLight)
                                    : (detail::isDark(theme) ? detail::kHoverAlphaDark
                                                             : detail::kHoverAlphaLight);
            context.drawShape(closeShape,
                              SolidBrush{theme.color(ColorRole::InverseOnSurface).withAlpha(alpha)});
        }
        paintIcon(context, out.close, standardIcon<StandardIcon::Close>(),
                  theme.color(ColorRole::InverseOnSurface), kCloseIcon);
        if (view.focused && view.active == SnackbarView::kClose) {
            StrokeStyle ring;
            ring.width = detail::kFocusWidth;
            ring.offset = detail::kFocusGap + detail::kFocusWidth * 0.5f;
            ring.brush = SolidBrush{theme.color(ColorRole::InversePrimary)};
            context.drawShape(closeShape, Brush::none(), ring);
        }
    }
    if (reveal < 1.0f) {
        context.popLayer();
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<SnackbarVisual> createSnackbarVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydaySnackbarVisual>(host);
}

} // namespace jewel::style
