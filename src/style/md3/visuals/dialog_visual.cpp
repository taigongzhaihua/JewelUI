#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

#include "interaction_feedback.hpp"
#include "popup_shadow.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 对话框（m3.material.io / md.comp.dialog）：`surface-container-high` 的容器、
// `corner-extra-large`（28 DIP）、`elevation` 3、四周 24 DIP 内边距，宽度夹在 280..560。
constexpr float kPadding = 24.0f;
constexpr float kMinWidth = 280.0f;
constexpr float kMaxWidth = 560.0f;
// 卡片离窗口边缘留的边距：窗口很窄时由它决定上限。
constexpr float kScreenMargin = 24.0f;
// 标题与正文之间、正文与动作区之间。
constexpr float kTitleGap = 16.0f;
constexpr float kActionsGap = 24.0f;
// 动作按钮是与按钮一样的文本按钮：40 DIP 高、最小 64 宽、左右 12 内边距、药丸形。
constexpr float kActionHeight = 40.0f;
constexpr float kActionMinWidth = 64.0f;
constexpr float kActionPaddingX = 12.0f;
constexpr float kActionGap = 8.0f;
constexpr float kActionRowGap = 8.0f;
// 焦点环外扩量与按钮一致：环的中线落在容器外 3.5 DIP。
constexpr float kFocusRingOffset = 3.5f;
// 遮罩：MD3 的 `scrim` 盖 32%。
constexpr float kScrimAlpha = 0.32f;
// 禁用按钮的文字透明度（与按钮一致）。
constexpr float kDisabledAlpha = 0.38f;

} // namespace

// MD3 的对话框外观：全窗遮罩 + 居中卡片，卡片里从上到下是标题、正文与动作按钮。
//
// 动作按钮复用按钮那套交互反馈（状态层、水波纹、焦点环），只是按钮本身由这里画：
// 指针反馈与键盘高亮各占一个 `InteractionFeedback`，因为两者可以同时留在不同按钮上。
class Md3DialogVisual final : public DialogVisual {
public:
    explicit Md3DialogVisual(VisualHost& host)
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
    // 一次布局算出来的全部矩形：绘制、命中与卡片边界共用同一份几何。
    struct Layout {
        Rect card;
        Rect title;
        Rect message;
        std::vector<Rect> actions;
        bool hasTitle = false;
        bool hasMessage = false;
    };

    Layout layout(const DialogView& view) const;
    TextLayout layoutText(const DialogView& view, std::string_view text, TypeScale scale,
                          float width, const Brush& foreground) const;
    float naturalWidth(const DialogView& view, std::string_view text, TypeScale scale) const;
    float naturalActionWidth(const DialogView& view, const DialogAction& action) const;
    Brush textBrush(const DialogView& view, ColorRole role, float alpha = 1.0f) const;
    Shape cardShape(const DialogView& view, const Rect& card) const;
    Shape actionShape(const DialogView& view, const Rect& box) const;

    VisualHost& host_;
    // 指针悬停/按下的状态层与水波纹，以及键盘高亮的状态层与焦点环。
    InteractionFeedback pointer_;
    InteractionFeedback active_;
};

Brush Md3DialogVisual::textBrush(const DialogView& view, ColorRole role, float alpha) const {
    const Brush brush = host_.resolveVisualForeground(view.theme.brush(role));
    if (alpha >= 1.0f) {
        return brush;
    }
    if (const std::optional<Color> flat = brush.flatColor(); flat.has_value()) {
        return SolidBrush{flat->withAlpha(alpha)};
    }
    return brush.withOpacity(alpha);
}

TextLayout Md3DialogVisual::layoutText(const DialogView& view, std::string_view text,
                                       TypeScale scale, float width,
                                       const Brush& foreground) const {
    const TypeStyle& type = view.theme.typography(scale);
    TextStyle style;
    style.font = host_.resolveVisualFont(type.font);
    style.lineHeight = type.lineHeight;
    style.letterSpacing = type.letterSpacing;
    style.wrapping = TextWrapping::Wrap;
    style.foreground = foreground;
    return TextLayout::create(text, style, width, view.dpiScale);
}

float Md3DialogVisual::naturalWidth(const DialogView& view, std::string_view text,
                                    TypeScale scale) const {
    // 不限制宽度的排版量出来的是文字自然有多宽（`TextLayout` 会把给定的宽度当盒宽返回）。
    return layoutText(view, text, scale, 0.0f, textBrush(view, ColorRole::OnSurface)).width();
}

float Md3DialogVisual::naturalActionWidth(const DialogView& view, const DialogAction& action) const {
    const float ink =
        layoutText(view, action.label, TypeScale::LabelLarge, 0.0f,
                   textBrush(view, ColorRole::Primary))
            .width();
    return (std::max)(ink + 2.0f * kActionPaddingX, kActionMinWidth);
}

Md3DialogVisual::Layout Md3DialogVisual::layout(const DialogView& view) const {
    Layout out;
    const Rect bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return out;
    }

    // 卡片宽度：按内容的自然宽夹到 MD3 的 280..560，再给窗口两边各留一圈边距。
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
    float actionTotal = 0.0f;
    for (const DialogAction& action : view.actions) {
        actionTotal += naturalActionWidth(view, action);
    }
    if (!view.actions.empty()) {
        actionTotal += kActionGap * static_cast<float>(view.actions.size() - 1);
    }
    natural = (std::max)(natural, actionTotal);
    const float cardWidth = (std::clamp)(natural + 2.0f * kPadding, minWidth, maxWidth);
    const float innerWidth = (std::max)(cardWidth - 2.0f * kPadding, 0.0f);

    // 给定卡片宽度之后才排得出标题与正文的高度（正文会折行）。
    const float titleHeight =
        view.title.empty()
            ? 0.0f
            : layoutText(view, view.title, TypeScale::HeadlineSmall, innerWidth,
                         textBrush(view, ColorRole::OnSurface))
                  .height();
    const float messageHeight =
        view.message.empty()
            ? 0.0f
            : layoutText(view, view.message, TypeScale::BodyMedium, innerWidth,
                         textBrush(view, ColorRole::OnSurfaceVariant))
                  .height();

    // 动作按钮折行：一行放不下就换一行，每行都靠右对齐。
    struct Row {
        std::vector<std::size_t> items;
        float width = 0.0f;
    };
    std::vector<float> actionWidths(view.actions.size(), 0.0f);
    std::vector<Row> rows;
    for (std::size_t index = 0; index < view.actions.size(); ++index) {
        const float width = (std::min)(naturalActionWidth(view, view.actions[index]), innerWidth);
        actionWidths[index] = width;
        if (rows.empty() || rows.back().width + kActionGap + width > innerWidth) {
            rows.push_back(Row{});
        }
        Row& row = rows.back();
        if (!row.items.empty()) {
            row.width += kActionGap;
        }
        row.items.push_back(index);
        row.width += width;
    }
    const float actionsHeight =
        rows.empty() ? 0.0f
                     : static_cast<float>(rows.size()) * kActionHeight +
                           static_cast<float>(rows.size() - 1) * kActionRowGap;

    const bool hasTitle = !view.title.empty();
    const bool hasMessage = !view.message.empty();
    float naturalHeight = 2.0f * kPadding + titleHeight + messageHeight + actionsHeight;
    if (hasTitle && hasMessage) {
        naturalHeight += kTitleGap;
    }
    if (!rows.empty()) {
        naturalHeight += kActionsGap;
    }

    // 卡片在窗口里居中；窗口太矮时夹到边距以内（正文随之被裁剪）。
    const float maxHeight = (std::max)(bounds.height - 2.0f * kScreenMargin, 0.0f);
    const float cardHeight = (std::min)(naturalHeight, maxHeight);
    out.card = Rect{bounds.x + (bounds.width - cardWidth) * 0.5f,
                    bounds.y + (bounds.height - cardHeight) * 0.5f, cardWidth, cardHeight};
    out.hasTitle = hasTitle;
    out.hasMessage = hasMessage;

    // 动作按钮贴着卡片底部（内边距以内），自上而下排、每行靠右。
    out.actions.assign(view.actions.size(), Rect{});
    if (!rows.empty()) {
        float rowTop = out.card.bottom() - kPadding - actionsHeight;
        for (const Row& row : rows) {
            float x = out.card.right() - kPadding - row.width;
            for (const std::size_t index : row.items) {
                out.actions[index] = Rect{x, rowTop, actionWidths[index], kActionHeight};
                x += actionWidths[index] + kActionGap;
            }
            rowTop += kActionHeight + kActionRowGap;
        }
    }

    // 标题、正文从上往下排；空间不够时正文（甚至标题）被裁到动作区上方。
    const float contentBottom =
        rows.empty() ? out.card.bottom() - kPadding
                     : out.card.bottom() - kPadding - actionsHeight - kActionsGap;
    const float x = out.card.x + kPadding;
    float cursor = out.card.y + kPadding;
    if (hasTitle) {
        const float fit = (std::max)(contentBottom - cursor, 0.0f);
        const float height = (std::min)(titleHeight, fit);
        out.title = Rect{x, cursor, innerWidth, height};
        cursor += height;
        if (hasMessage && height >= titleHeight) {
            cursor += kTitleGap;
        }
    }
    if (hasMessage) {
        const float fit = (std::max)(contentBottom - cursor, 0.0f);
        out.message = Rect{x, cursor, innerWidth, (std::min)(messageHeight, fit)};
    }
    return out;
}

Size Md3DialogVisual::measure(const DialogView& view, Size available) {
    // 用一块虚构的可用区域算一遍布局：卡片宽高与窗口里的那一次完全同源。
    const float width = std::isfinite(available.width)
                            ? (std::max)(available.width, 0.0f)
                            : kMaxWidth + 2.0f * kScreenMargin;
    const float height = std::isfinite(available.height) ? (std::max)(available.height, 0.0f)
                                                         : 1.0e6f;
    DialogView probe = view;
    probe.bounds = Rect{0.0f, 0.0f, width, height};
    const Layout result = layout(probe);
    return Size{result.card.width, result.card.height};
}

Rect Md3DialogVisual::cardBounds(const DialogView& view) const { return layout(view).card; }

Rect Md3DialogVisual::actionBounds(const DialogView& view, std::size_t index) const {
    const Layout result = layout(view);
    return index < result.actions.size() ? result.actions[index] : Rect{};
}

std::size_t Md3DialogVisual::actionAt(const DialogView& view, Point point) const {
    const Layout result = layout(view);
    for (std::size_t index = 0; index < result.actions.size(); ++index) {
        const Rect& box = result.actions[index];
        if (box.width > 0.0f && box.height > 0.0f && box.contains(point)) {
            return index;
        }
    }
    return DialogView::kNoAction;
}

Shape Md3DialogVisual::cardShape(const DialogView& view, const Rect& card) const {
    const float radius = view.theme.cornerRadius(ShapeScale::ExtraLarge);
    return rectShape(card, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Shape Md3DialogVisual::actionShape(const DialogView& view, const Rect& box) const {
    // 药丸形：`Full` 是短边的比例，短边在这里就是按钮高。
    const float full = view.theme.cornerRadius(ShapeScale::Full,
                                               (std::min)(box.width, box.height));
    return rectShape(box, host_.resolveVisualCorners(CornerRadii::uniform(full)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

void Md3DialogVisual::stateChanged(const DialogView& view) {
    pointer_.stateChanged(view.theme, view.hovered != DialogView::kNoAction,
                          view.pressed != DialogView::kNoAction, false);
    active_.stateChanged(view.theme, false, false,
                         view.focused && view.active != DialogView::kNoAction);
}

void Md3DialogVisual::pressed(const DialogView& view, Point position) {
    (void)view;
    pointer_.pressed(position);
}

void Md3DialogVisual::released(const DialogView& view) {
    (void)view;
    pointer_.released();
}

void Md3DialogVisual::paint(PaintContext& context, const DialogView& view) {
    const Theme& theme = view.theme;
    // 遮罩铺满整个控件（整窗）：底下什么都点不到，视觉上也退到后面去。
    if (view.bounds.width > 0.0f && view.bounds.height > 0.0f) {
        context.drawShape(rectShape(view.bounds),
                          SolidBrush{theme.color(ColorRole::Scrim).withAlpha(kScrimAlpha)});
    }

    const Layout result = layout(view);
    if (!(result.card.width > 0.0f) || !(result.card.height > 0.0f)) {
        return;
    }
    const Shape card = cardShape(view, result.card);
    // 阴影压在容器下面；与菜单、提示条同一套柔和阴影（高度档位在 PC 上又小又硬）。
    paintPopupShadow(context, host_, theme, card);
    const Brush container = host_.resolveVisualBackground(theme.brush(ColorRole::SurfaceContainerHigh));
    if (!container.isNone()) {
        context.drawShape(card, container);
    }

    if (result.hasTitle && !result.title.isEmpty()) {
        const TextLayout title = layoutText(view, view.title, TypeScale::HeadlineSmall,
                                            result.title.width,
                                            textBrush(view, ColorRole::OnSurface));
        context.pushClip(result.title);
        context.drawText(title, Point{result.title.x, result.title.y});
        context.popClip();
    }
    if (result.hasMessage && !result.message.isEmpty()) {
        const TextLayout message = layoutText(view, view.message, TypeScale::BodyMedium,
                                              result.message.width,
                                              textBrush(view, ColorRole::OnSurfaceVariant));
        context.pushClip(result.message);
        context.drawText(message, Point{result.message.x, result.message.y});
        context.popClip();
    }

    // 动作按钮：文本按钮的交互反馈（悬停/焦点状态层 + 水波纹 + 焦点环）与标签。
    const Color tint = theme.color(ColorRole::Primary);
    for (std::size_t index = 0; index < view.actions.size(); ++index) {
        const Rect& box = result.actions[index];
        if (box.width <= 0.0f || box.height <= 0.0f) {
            continue;
        }
        const DialogAction& action = view.actions[index];
        const Shape pill = actionShape(view, box);
        if (action.enabled) {
            if (index == view.hovered) {
                pointer_.paintStateLayers(context, pill, tint);
            }
            if (index == view.pressed) {
                pointer_.paintRipple(context, pill, box, tint);
            }
            if (view.focused && index == view.active) {
                active_.paintStateLayers(context, pill, tint);
            }
        }
        if (action.label.empty()) {
            continue;
        }
        const float inkWidth =
            (std::min)(naturalWidth(view, action.label, TypeScale::LabelLarge), box.width);
        const TextLayout label =
            layoutText(view, action.label, TypeScale::LabelLarge, box.width,
                       textBrush(view, ColorRole::Primary,
                                 action.enabled ? 1.0f : kDisabledAlpha));
        const Point origin{box.x + (box.width - inkWidth) * 0.5f,
                           box.y + (std::max)((box.height - label.height()) * 0.5f, 0.0f)};
        context.drawText(label, origin);
        if (action.enabled && view.focused && index == view.active) {
            active_.paintFocus(context, theme, pill, kFocusRingOffset);
        }
    }
}

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<DialogVisual> createDialogVisual(VisualHost& host) {
    return std::make_unique<md3::Md3DialogVisual>(host);
}

} // namespace jewel::style
