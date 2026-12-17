#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>

#include "interaction_feedback.hpp"
#include "popup_shadow.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 Snackbar（md.comp.snackbar）：反色容器 + 消息文字 + 可选动作/关闭按钮。
// 单行 48 DIP、双行 68 DIP；底部居中，距窗口底 16 DIP。
constexpr float kScreenMargin = 16.0f;
constexpr float kBottomOffset = 16.0f;
constexpr float kMinWidth = 344.0f;
constexpr float kMaxWidth = 672.0f;
constexpr float kCompactBreakpoint = 600.0f;
constexpr float kPaddingInline = 16.0f;
constexpr float kActionEndPadding = 8.0f;
constexpr float kActionGap = 4.0f;
constexpr float kActionHeight = 40.0f;
constexpr float kActionPaddingX = 12.0f;
constexpr float kCloseSlot = 48.0f;
constexpr float kCloseButton = 40.0f;
constexpr float kIconSize = 24.0f;
// 文本的上下各 14 DIP：BodyMedium 行高 20 → 单行 48，双行 40 + 28 = 68。
constexpr float kVerticalPadding = 14.0f;
// 出现/收起时容器自底向上滑入的距离，与出现进度相乘。
constexpr float kRevealOffset = 8.0f;
// 动作与关闭按钮的焦点环外扩量（与按钮、对话框一致）。
constexpr float kFocusRingOffset = 3.5f;

struct Layout {
    Rect card;
    Rect label;
    Rect action;
    Rect close;
    bool hasText = false;
    bool hasAction = false;
    bool hasClose = false;
};

Rect shifted(const Rect& rect, Point offset) {
    return Rect{rect.x + offset.x, rect.y + offset.y, rect.width, rect.height};
}

} // namespace

// MD3 的消息条外观：底部居中的反色卡片，文字在左，动作与关闭按钮在右。
class Md3SnackbarVisual final : public SnackbarVisual {
public:
    explicit Md3SnackbarVisual(VisualHost& host) : host_(host), pointer_(host), active_(host) {}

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
    Layout layout(const SnackbarView& view) const;
    float cardWidth(const SnackbarView& view) const;
    float naturalWidth(const SnackbarView& view) const;
    TextLayout layoutText(const SnackbarView& view, std::string_view text, TypeScale scale,
                          float width, const Brush& foreground, TextAlignment alignment,
                          TextWrapping wrapping, std::uint32_t maxLines,
                          TextTrimming trimming) const;
    float naturalTextWidth(const SnackbarView& view, std::string_view text, TypeScale scale) const;
    float actionWidth(const SnackbarView& view) const;
    Brush textBrush(const SnackbarView& view, ColorRole role) const;
    Shape cardShape(const SnackbarView& view, const Rect& card) const;
    Shape pillShape(const SnackbarView& view, const Rect& box) const;
    void paintAction(PaintContext& context, const SnackbarView& view, const Layout& result,
                     const Point& offset) const;
    void paintClose(PaintContext& context, const SnackbarView& view, const Layout& result,
                    const Point& offset) const;
    void paintIcon(PaintContext& context, const Rect& box, const Color& tint) const;

    VisualHost& host_;
    InteractionFeedback pointer_;
    InteractionFeedback active_;
};

Brush Md3SnackbarVisual::textBrush(const SnackbarView& view, ColorRole role) const {
    return host_.resolveVisualForeground(view.theme.brush(role));
}

TextLayout Md3SnackbarVisual::layoutText(const SnackbarView& view, std::string_view text,
                                         TypeScale scale, float width, const Brush& foreground,
                                         TextAlignment alignment, TextWrapping wrapping,
                                         std::uint32_t maxLines, TextTrimming trimming) const {
    const TypeStyle& type = view.theme.typography(scale);
    TextStyle style;
    style.font = host_.resolveVisualFont(type.font);
    style.lineHeight = type.lineHeight;
    style.letterSpacing = type.letterSpacing;
    style.alignment = alignment;
    style.wrapping = wrapping;
    style.maxLines = maxLines;
    style.trimming = trimming;
    style.foreground = foreground;
    return TextLayout::create(text, style, width, view.dpiScale);
}

float Md3SnackbarVisual::naturalTextWidth(const SnackbarView& view, std::string_view text,
                                          TypeScale scale) const {
    if (text.empty()) {
        return 0.0f;
    }
    return layoutText(view, text, scale, 0.0f, textBrush(view, ColorRole::InverseOnSurface),
                      TextAlignment::Start, TextWrapping::NoWrap, 1, TextTrimming::None)
        .width();
}

float Md3SnackbarVisual::actionWidth(const SnackbarView& view) const {
    if (view.action.empty()) {
        return 0.0f;
    }
    const float ink =
        layoutText(view, view.action, TypeScale::LabelLarge, 0.0f,
                   textBrush(view, ColorRole::InversePrimary), TextAlignment::Start,
                   TextWrapping::NoWrap, 1, TextTrimming::None)
            .width();
    return ink + 2.0f * kActionPaddingX;
}

float Md3SnackbarVisual::naturalWidth(const SnackbarView& view) const {
    const bool hasAction = !view.action.empty();
    float width = kPaddingInline + naturalTextWidth(view, view.text, TypeScale::BodyMedium);
    if (hasAction) {
        width += kActionGap + actionWidth(view);
    }
    if (view.closeIcon) {
        width += kActionGap + kCloseSlot;
    } else if (hasAction) {
        width += kActionEndPadding;
    } else {
        width += kPaddingInline;
    }
    return width;
}

float Md3SnackbarVisual::cardWidth(const SnackbarView& view) const {
    const float boundsWidth = (std::max)(view.bounds.width, 0.0f);
    const float available = (std::max)(boundsWidth - 2.0f * kScreenMargin, 0.0f);
    if (!(available > 0.0f)) {
        return 0.0f;
    }
    if (boundsWidth < kCompactBreakpoint) {
        // 窄宿主：容器铺满可用宽度，两边各留 16 DIP。
        return available;
    }
    const float upper = (std::min)(kMaxWidth, available);
    const float lower = (std::min)(kMinWidth, upper);
    return std::clamp(naturalWidth(view), lower, upper);
}

Layout Md3SnackbarVisual::layout(const SnackbarView& view) const {
    Layout out;
    const float width = cardWidth(view);
    if (!(width > 0.0f) || !(view.bounds.height > 0.0f)) {
        return out;
    }
    out.hasText = !view.text.empty();
    out.hasAction = !view.action.empty();
    out.hasClose = view.closeIcon;

    const float innerLeft = kPaddingInline;
    const float fullContent = (std::max)(width - 2.0f * kPaddingInline, 0.0f);
    const float actionW = (std::min)(actionWidth(view), fullContent);
    const float closeSlotW = out.hasClose ? kCloseSlot : 0.0f;
    const float actionsWidth =
        actionW + (out.hasClose ? (out.hasAction ? kActionGap : 0.0f) + closeSlotW : 0.0f);
    const float labelGap = (out.hasAction || out.hasClose) ? kActionGap : 0.0f;
    const float rightPadding = out.hasClose ? 0.0f : (out.hasAction ? kActionEndPadding : kPaddingInline);
    const float sameRowLabelWidth =
        (std::max)(width - innerLeft - rightPadding - actionsWidth - labelGap, 0.0f);

    const float labelWidth = (std::max)(sameRowLabelWidth, 1.0f);
    float labelHeight = 0.0f;
    if (out.hasText) {
        labelHeight = layoutText(view, view.text, TypeScale::BodyMedium, labelWidth,
                                 textBrush(view, ColorRole::InverseOnSurface),
                                 TextAlignment::Start, TextWrapping::Wrap, 2,
                                 TextTrimming::CharacterEllipsis)
                          .height();
    }

    // MD3 单行 48 DIP、双行 68 DIP：文本折行时动作仍在右端垂直居中。
    const float cardHeight = (std::max)(48.0f, labelHeight + 2.0f * kVerticalPadding);

    const float cardX = (view.bounds.width - width) * 0.5f;
    const float cardY = (std::max)(view.bounds.height - kBottomOffset - cardHeight, 0.0f);
    out.card = Rect{cardX, cardY, width, cardHeight};

    if (out.hasText) {
        out.label = Rect{out.card.x + innerLeft, out.card.y + (cardHeight - labelHeight) * 0.5f,
                         labelWidth, labelHeight};
    }

    // 右端按钮：关闭按钮占 48 DIP 的槽（交互区域 40 DIP 居中），动作按钮在它左边。
    if (out.hasClose) {
        out.close = Rect{out.card.right() - kCloseSlot + (kCloseSlot - kCloseButton) * 0.5f,
                         out.card.y + (cardHeight - kCloseButton) * 0.5f, kCloseButton,
                         kCloseButton};
    }
    if (out.hasAction) {
        float actionRight = out.card.right() - kActionEndPadding;
        if (out.hasClose) {
            actionRight = out.card.right() - kCloseSlot - kActionGap;
        }
        out.action = Rect{actionRight - actionW, out.card.y + (cardHeight - kActionHeight) * 0.5f,
                          actionW, kActionHeight};
    }

    return out;
}

Size Md3SnackbarVisual::measure(const SnackbarView& view, Size available) {
    const float width = std::isfinite(available.width)
                            ? (std::max)(available.width, 0.0f)
                            : kMaxWidth + 2.0f * kScreenMargin;
    const float height = std::isfinite(available.height) ? (std::max)(available.height, 0.0f)
                                                         : 1.0e6f;
    SnackbarView probe = view;
    probe.bounds = Rect{0.0f, 0.0f, width, height};
    const Layout result = layout(probe);
    return Size{result.card.width, result.card.height};
}

Rect Md3SnackbarVisual::cardBounds(const SnackbarView& view) const { return layout(view).card; }

Rect Md3SnackbarVisual::targetBounds(const SnackbarView& view, std::size_t target) const {
    const Layout result = layout(view);
    if (target == SnackbarView::kAction) {
        return result.action;
    }
    if (target == SnackbarView::kClose) {
        return result.close;
    }
    return Rect{};
}

std::size_t Md3SnackbarVisual::targetAt(const SnackbarView& view, Point point) const {
    const Layout result = layout(view);
    if (result.hasClose && result.close.width > 0.0f && result.close.height > 0.0f &&
        result.close.contains(point)) {
        return SnackbarView::kClose;
    }
    if (result.hasAction && result.action.width > 0.0f && result.action.height > 0.0f &&
        result.action.contains(point)) {
        return SnackbarView::kAction;
    }
    return SnackbarView::kNoAction;
}

Shape Md3SnackbarVisual::cardShape(const SnackbarView& view, const Rect& card) const {
    const float radius = view.theme.cornerRadius(ShapeScale::ExtraSmall);
    return rectShape(card, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Shape Md3SnackbarVisual::pillShape(const SnackbarView& view, const Rect& box) const {
    const float radius =
        view.theme.cornerRadius(ShapeScale::Full, (std::min)(box.width, box.height));
    return rectShape(box, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Shape Md3SnackbarVisual::surface(const SnackbarView& view) const {
    const Rect card = cardBounds(view);
    if (!(card.width > 0.0f) || !(card.height > 0.0f)) {
        return Shape{};
    }
    return cardShape(view, card);
}

void Md3SnackbarVisual::stateChanged(const SnackbarView& view) {
    pointer_.stateChanged(view.theme, view.hovered != SnackbarView::kNoAction,
                          view.pressed != SnackbarView::kNoAction, false);
    active_.stateChanged(view.theme, false, false,
                         view.focused && view.active != SnackbarView::kNoAction);
}

void Md3SnackbarVisual::pressed(const SnackbarView& view, Point position) {
    (void)view;
    pointer_.pressed(position);
}

void Md3SnackbarVisual::released(const SnackbarView& view) {
    (void)view;
    pointer_.released();
}

void Md3SnackbarVisual::paintIcon(PaintContext& context, const Rect& box, const Color& tint) const {
    const SvgDocument icon = standardIcon(StandardIcon::Close);
    if (icon.isEmpty()) {
        return;
    }
    const float size = (std::min)(kIconSize, (std::min)(box.width, box.height));
    if (!(size > 0.0f)) {
        return;
    }
    const Rect target{box.x + (box.width - size) * 0.5f, box.y + (box.height - size) * 0.5f, size,
                      size};
    const Transform2D transform =
        icon.placement(Size{size, size}, SvgAspectRatio{SvgAlign::MidMid, false})
            .then(Transform2D::translation(Point{target.x, target.y}));
    for (const SvgShape& shape : icon.toShapes(SvgPalette{.currentColor = tint})) {
        const Shape geometry = shape.shape.transformed(transform);
        if (geometry.isEmpty()) {
            continue;
        }
        const Shape clip = shape.clip.isEmpty() ? Shape{} : shape.clip.transformed(transform);
        if (!clip.isEmpty()) {
            context.pushClip(clip);
        }
        context.drawShape(geometry, shape.fill, shape.stroke);
        if (!clip.isEmpty()) {
            context.popClip();
        }
    }
}

void Md3SnackbarVisual::paintAction(PaintContext& context, const SnackbarView& view,
                                    const Layout& result, const Point& offset) const {
    if (!result.hasAction || result.action.width <= 0.0f || result.action.height <= 0.0f) {
        return;
    }
    const Rect box = shifted(result.action, offset);
    const Shape pill = pillShape(view, box);
    const Color tint = view.theme.color(ColorRole::InversePrimary);
    if (view.hovered == SnackbarView::kAction) {
        pointer_.paintStateLayers(context, pill, tint);
    }
    if (view.pressed == SnackbarView::kAction) {
        pointer_.paintRipple(context, pill, box, tint);
    }
    if (view.focused && view.active == SnackbarView::kAction) {
        active_.paintStateLayers(context, pill, tint);
    }
    const TextLayout label =
        layoutText(view, view.action, TypeScale::LabelLarge, box.width,
                   textBrush(view, ColorRole::InversePrimary), TextAlignment::Start,
                   TextWrapping::NoWrap, 1, TextTrimming::CharacterEllipsis);
    const float inkWidth = (std::min)(naturalTextWidth(view, view.action, TypeScale::LabelLarge),
                                      box.width);
    context.drawText(label,
                     Point{box.x + (box.width - inkWidth) * 0.5f,
                           box.y + (std::max)((box.height - label.height()) * 0.5f, 0.0f)});
    if (view.focused && view.active == SnackbarView::kAction) {
        active_.paintFocus(context, view.theme, pill, kFocusRingOffset);
    }
}

void Md3SnackbarVisual::paintClose(PaintContext& context, const SnackbarView& view,
                                   const Layout& result, const Point& offset) const {
    if (!result.hasClose || result.close.width <= 0.0f || result.close.height <= 0.0f) {
        return;
    }
    const Rect box = shifted(result.close, offset);
    const Shape pill = pillShape(view, box);
    const Color tint = view.theme.color(ColorRole::InverseOnSurface);
    if (view.hovered == SnackbarView::kClose) {
        pointer_.paintStateLayers(context, pill, tint);
    }
    if (view.pressed == SnackbarView::kClose) {
        pointer_.paintRipple(context, pill, box, tint);
    }
    if (view.focused && view.active == SnackbarView::kClose) {
        active_.paintStateLayers(context, pill, tint);
    }
    paintIcon(context, box, tint);
    if (view.focused && view.active == SnackbarView::kClose) {
        active_.paintFocus(context, view.theme, pill, kFocusRingOffset);
    }
}

void Md3SnackbarVisual::paint(PaintContext& context, const SnackbarView& view) {
    const float reveal = std::clamp(view.reveal, 0.0f, 1.0f);
    if (!(reveal > 0.0f)) {
        return;
    }
    const Layout result = layout(view);
    if (!(result.card.width > 0.0f) || !(result.card.height > 0.0f)) {
        return;
    }
    // 出现/收起：自底向上一小段位移 + 整层淡入淡出；正常显示时不建图层。
    const Point offset{0.0f, (1.0f - reveal) * kRevealOffset};
    if (reveal < 0.999f) {
        context.pushLayer(reveal);
    }

    const Rect card = shifted(result.card, offset);
    const Shape cardOutline = cardShape(view, card);
    paintPopupShadow(context, host_, view.theme, cardOutline);
    const Brush container =
        host_.resolveVisualBackground(view.theme.brush(ColorRole::InverseSurface));
    if (!container.isNone()) {
        context.drawShape(cardOutline, container);
    }

    if (result.hasText && !result.label.isEmpty()) {
        const Rect label = shifted(result.label, offset);
        const TextLayout text =
            layoutText(view, view.text, TypeScale::BodyMedium, label.width,
                       textBrush(view, ColorRole::InverseOnSurface), TextAlignment::Start,
                       TextWrapping::Wrap, 2, TextTrimming::CharacterEllipsis);
        context.pushClip(label);
        context.drawText(text, Point{label.x, label.y});
        context.popClip();
    }

    paintAction(context, view, result, offset);
    paintClose(context, view, result, offset);

    if (reveal < 0.999f) {
        context.popLayer();
    }
}

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<SnackbarVisual> createSnackbarVisual(VisualHost& host) {
    return std::make_unique<md3::Md3SnackbarVisual>(host);
}

} // namespace jewel::style
