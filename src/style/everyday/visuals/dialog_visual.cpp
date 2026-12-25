#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>
#include <vector>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 对话框（设计 10 §7.4）：模态遮罩为半透明 Scrim 纯色（浅色 0.28、深色
// 0.44），不使用背景模糊；容器为纯色浮层表面、OutlineVariant 1 DIP、圆角 12、内距 24、
// 中性 Level4 阴影；标题与正文间距 12，正文与操作区 24，按钮间距 8；操作按钮高 32、
// 最小宽 64、水平内距 12。
constexpr float kPadding = 24.0f;
constexpr float kMinWidth = 280.0f;
constexpr float kMaxWidth = 560.0f;
constexpr float kScreenMargin = 24.0f;
constexpr float kTitleGap = 12.0f;
constexpr float kActionsGap = 24.0f;
constexpr float kActionHeight = 32.0f;
constexpr float kActionMinWidth = 64.0f;
constexpr float kActionPaddingX = 12.0f;
constexpr float kActionGap = 8.0f;
constexpr float kRadius = 12.0f;
constexpr float kScrimAlphaLight = 0.28f;
constexpr float kScrimAlphaDark = 0.44f;

struct DialogLayout {
    Rect card;
    Rect title;
    Rect message;
    std::vector<Rect> actions;
    bool hasTitle = false;
    bool hasMessage = false;
};

class EverydayDialogVisual final : public DialogVisual {
public:
    explicit EverydayDialogVisual(VisualHost& host)
        : host_(host), pointer_(host), active_(host) {}

    Size measure(const DialogView& view, Size available) override;
    Rect cardBounds(const DialogView& view) const override;
    Rect actionBounds(const DialogView& view, std::size_t index) const override;
    std::size_t actionAt(const DialogView& view, Point point) const override;
    void stateChanged(const DialogView& view) override;
    void pressed(const DialogView& view, Point position) override;
    void released(const DialogView& view) override;
    void paint(PaintContext& context, const DialogView& view) override;

private:
    DialogLayout layout(const DialogView& view) const;
    TextLayout layoutText(const DialogView& view,
                          std::string_view text,
                          TypeScale scale,
                          float width) const;
    float naturalWidth(const DialogView& view, std::string_view text, TypeScale scale) const;
    float actionNaturalWidth(const DialogView& view, const DialogAction& action) const;
    bool isPrimaryAction(const DialogView& view, std::size_t index) const noexcept;

    VisualHost& host_;
    detail::InteractionFeedback pointer_;
    detail::InteractionFeedback active_;
};

bool EverydayDialogVisual::isPrimaryAction(const DialogView& view,
                                           std::size_t index) const noexcept {
    // 动作没有角色字段：按平台惯例把最右侧可用的动作视为主操作。
    return index + 1 == view.actions.size() && view.actions[index].enabled;
}

TextLayout EverydayDialogVisual::layoutText(const DialogView& view,
                                            std::string_view text,
                                            TypeScale scale,
                                            float width) const {
    TextStyle style =
        detail::textStyle(host_, view.theme, scale, view.theme.brush(ColorRole::OnSurface));
    style.wrapping = TextWrapping::Wrap;
    return TextLayout::create(text, style, width, view.dpiScale);
}

float EverydayDialogVisual::naturalWidth(const DialogView& view,
                                         std::string_view text,
                                         TypeScale scale) const {
    return layoutText(view, text, scale, 0.0f).width();
}

float EverydayDialogVisual::actionNaturalWidth(const DialogView& view,
                                               const DialogAction& action) const {
    const float ink = layoutText(view, action.label, TypeScale::LabelLarge, 0.0f).width();
    return (std::max)(ink + 2.0f * kActionPaddingX, kActionMinWidth);
}

DialogLayout EverydayDialogVisual::layout(const DialogView& view) const {
    DialogLayout out;
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return out;
    }
    const float maxWidth =
        (std::max)((std::min)(kMaxWidth, bounds.width - 2.0f * kScreenMargin), 0.0f);
    const float minWidth = (std::min)(kMinWidth, maxWidth);
    float natural = 0.0f;
    if (!view.title.empty()) {
        natural = (std::max)(natural, naturalWidth(view, view.title, TypeScale::HeadlineSmall));
    }
    if (!view.message.empty()) {
        natural = (std::max)(natural, naturalWidth(view, view.message, TypeScale::BodyMedium));
    }
    float actionsWidth = 0.0f;
    for (std::size_t index = 0; index < view.actions.size(); ++index) {
        if (index > 0) {
            actionsWidth += kActionGap;
        }
        actionsWidth += actionNaturalWidth(view, view.actions[index]);
    }
    natural = (std::max)(natural, actionsWidth);
    const float cardWidth =
        (std::max)(minWidth, (std::min)(natural + 2.0f * kPadding, maxWidth));
    const float innerWidth = (std::max)(cardWidth - 2.0f * kPadding, 0.0f);

    float y = kPadding;
    if (!view.title.empty()) {
        const TextLayout title =
            layoutText(view, view.title, TypeScale::HeadlineSmall, innerWidth);
        out.title = Rect{0.0f, y, innerWidth, title.height()};
        out.hasTitle = true;
        y += title.height();
    }
    if (!view.message.empty()) {
        if (out.hasTitle) {
            y += kTitleGap;
        }
        const TextLayout message =
            layoutText(view, view.message, TypeScale::BodyMedium, innerWidth);
        out.message = Rect{0.0f, y, innerWidth, message.height()};
        out.hasMessage = true;
        y += message.height();
    }
    if (!view.actions.empty()) {
        y += kActionsGap;
        float rowWidth = 0.0f;
        std::vector<float> widths;
        widths.reserve(view.actions.size());
        for (const DialogAction& action : view.actions) {
            const float width = actionNaturalWidth(view, action);
            widths.push_back(width);
            rowWidth += width;
        }
        rowWidth += kActionGap * static_cast<float>(view.actions.size() - 1);
        rowWidth = (std::min)(rowWidth, innerWidth);
        float x = innerWidth - rowWidth;
        for (std::size_t index = 0; index < view.actions.size(); ++index) {
            const float width = (std::min)(widths[index], rowWidth);
            out.actions.push_back(Rect{x, y, width, kActionHeight});
            x += width + kActionGap;
        }
        y += kActionHeight;
    }
    const float cardHeight = y + kPadding;
    const float clampedHeight = (std::min)(cardHeight, bounds.height);
    out.card = Rect{bounds.x + (bounds.width - cardWidth) * 0.5f,
                    bounds.y + (bounds.height - clampedHeight) * 0.5f, cardWidth,
                    clampedHeight};
    const float dx = out.card.x + kPadding;
    const float dy = out.card.y;
    out.title.x += dx;
    out.title.y += dy;
    out.message.x += dx;
    out.message.y += dy;
    for (Rect& action : out.actions) {
        action.x += dx;
        action.y += dy;
    }
    return out;
}

Size EverydayDialogVisual::measure(const DialogView& view, Size available) {
    const DialogLayout out = layout(view);
    if (out.card.isEmpty()) {
        return Size{};
    }
    const float width =
        std::isfinite(available.width) ? (std::min)(out.card.width, available.width)
                                       : out.card.width;
    const float height =
        std::isfinite(available.height) ? (std::min)(out.card.height, available.height)
                                        : out.card.height;
    return Size{width, height};
}

Rect EverydayDialogVisual::cardBounds(const DialogView& view) const {
    return layout(view).card;
}

Rect EverydayDialogVisual::actionBounds(const DialogView& view, std::size_t index) const {
    const DialogLayout out = layout(view);
    return index < out.actions.size() ? out.actions[index] : Rect{};
}

std::size_t EverydayDialogVisual::actionAt(const DialogView& view, Point point) const {
    const DialogLayout out = layout(view);
    for (std::size_t index = 0; index < out.actions.size(); ++index) {
        if (!view.actions[index].enabled) {
            continue;
        }
        if (out.actions[index].width > 0.0f && out.actions[index].height > 0.0f &&
            out.actions[index].contains(point)) {
            return index;
        }
    }
    return DialogView::kNoAction;
}

void EverydayDialogVisual::stateChanged(const DialogView& view) {
    pointer_.stateChanged(view.theme, true, view.hovered != DialogView::kNoAction,
                          view.pressed != DialogView::kNoAction, false);
    active_.stateChanged(view.theme, true, false, false,
                         view.focused && view.active != DialogView::kNoAction);
}

void EverydayDialogVisual::pressed(const DialogView& view, Point position) {
    pointer_.pressed(view.theme, position);
}

void EverydayDialogVisual::released(const DialogView& view) {
    pointer_.released(view.theme);
}

void EverydayDialogVisual::paint(PaintContext& context, const DialogView& view) {
    const DialogLayout out = layout(view);
    if (out.card.isEmpty()) {
        return;
    }
    const Theme& theme = view.theme;
    const Rect& bounds = view.bounds;
    if (detail::isHighContrast(theme)) {
        context.drawShape(rectShape(bounds), SolidBrush{theme.color(ColorRole::Surface)});
    } else {
        const float alpha = detail::isDark(theme) ? kScrimAlphaDark : kScrimAlphaLight;
        context.drawShape(rectShape(bounds),
                          SolidBrush{theme.color(ColorRole::Scrim).withAlpha(alpha)});
    }
    const Shape card = detail::roundedRect(host_, theme, out.card, kRadius);
    detail::paintElevatedShadow(context, host_, theme, card, ElevationLevel::Level4);
    const ColorRole surfaceRole = detail::isDark(theme) ? ColorRole::SurfaceBright
                                                        : ColorRole::SurfaceContainerLowest;
    detail::paintSurface(context, host_, theme, card, surfaceRole);
    const Color borderColor = detail::isHighContrast(theme) ? theme.color(ColorRole::Outline)
                                                             : theme.color(ColorRole::OutlineVariant);
    BorderStyle border = detail::uniformBorder(borderColor, detail::kStroke);
    if (const BorderStyle resolved = host_.resolveVisualBorder(border); !resolved.isEmpty()) {
        context.drawBorder(card, resolved);
    }
    if (out.hasTitle) {
        const TextLayout title =
            layoutText(view, view.title, TypeScale::HeadlineSmall, out.title.width);
        context.drawText(title, Point{out.title.x, out.title.y},
                         theme.brush(ColorRole::OnSurface));
    }
    if (out.hasMessage) {
        const TextLayout message =
            layoutText(view, view.message, TypeScale::BodyMedium, out.message.width);
        context.drawText(message, Point{out.message.x, out.message.y},
                         theme.brush(ColorRole::OnSurfaceVariant));
    }
    for (std::size_t index = 0; index < out.actions.size(); ++index) {
        const Rect& box = out.actions[index];
        const DialogAction& action = view.actions[index];
        const bool primary = isPrimaryAction(view, index);
        const Shape button = detail::roundedRect(host_, theme, box, 6.0f);
        ColorRole contentRole = primary ? ColorRole::OnPrimary : ColorRole::OnSurface;
        if (!action.enabled) {
            contentRole = ColorRole::OnSurface;
            context.drawShape(button, SolidBrush{detail::disabledBackground(theme)});
        } else if (primary) {
            detail::paintAccent(context, host_, theme, button, false);
        } else {
            detail::paintSurface(context, host_, theme, button, ColorRole::SurfaceContainerLowest);
            const Color buttonEdge = detail::isHighContrast(theme)
                                         ? theme.color(ColorRole::Outline)
                                         : theme.color(ColorRole::OutlineVariant);
            BorderStyle buttonBorder = detail::uniformBorder(buttonEdge, detail::kStroke);
            if (const BorderStyle resolved = host_.resolveVisualBorder(buttonBorder);
                !resolved.isEmpty()) {
                context.drawBorder(button, resolved);
            }
        }
        const detail::FeedbackColors colors =
            primary ? detail::primarySolidFeedback(theme) : detail::neutralFeedback(theme);
        if (action.enabled) {
            if (view.hovered == index || view.pressed == index) {
                if (view.hovered == index && view.pressed != index) {
                    const float alpha =
                        colors.solid ? detail::kSolidHoverAlpha
                                     : (detail::isDark(theme) ? detail::kHoverAlphaDark
                                                              : detail::kHoverAlphaLight);
                    context.drawShape(button, SolidBrush{colors.hover.withAlpha(alpha)});
                }
                if (view.pressed == index) {
                    const float alpha = colors.solid ? detail::kSolidPressAlpha
                                                     : (detail::isDark(theme)
                                                            ? detail::kPressAlphaDark
                                                            : detail::kPressAlphaLight);
                    context.drawShape(button, SolidBrush{colors.press.withAlpha(alpha)});
                }
            }
            if (view.focused && view.active == index) {
                StrokeStyle ring;
                ring.width = detail::kFocusWidth;
                ring.offset = detail::kFocusGap + detail::kFocusWidth * 0.5f;
                ring.brush = SolidBrush{theme.color(ColorRole::Primary)};
                context.drawShape(button, Brush::none(), ring);
            }
        }
        const Color textColor = action.enabled ? theme.color(contentRole)
                                               : detail::disabledText(theme);
        const float innerWidth = (std::max)(box.width - 2.0f * kActionPaddingX, 0.0f);
        const TextLayout natural =
            layoutText(view, action.label, TypeScale::LabelLarge, 0.0f);
        const float inkWidth = (std::min)(natural.width(), innerWidth);
        const TextLayout label =
            layoutText(view, action.label, TypeScale::LabelLarge, innerWidth);
        const Point origin{box.x + kActionPaddingX + (innerWidth - inkWidth) * 0.5f,
                           box.y + (box.height - label.height()) * 0.5f};
        context.drawText(label, origin, SolidBrush{textColor});
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<DialogVisual> createDialogVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayDialogVisual>(host);
}

} // namespace jewel::style
