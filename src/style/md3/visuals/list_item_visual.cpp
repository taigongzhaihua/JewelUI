#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>

#include "interaction_feedback.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 列表项几何（`md.comp.list.item`）：两侧 16 DIP 内边距、前置槽 24 DIP、前置与文字
// 之间 16 DIP 间距、上下各 8 DIP。
constexpr float kHorizontalInset = 16.0f;
constexpr float kVerticalInset = 8.0f;
constexpr float kLeadingSize = 24.0f;
constexpr float kTextGap = 16.0f;

// 最小高度：单行项 56 DIP，带辅助文本的两行项 72 DIP。行高不是内边距算出来的，而是
// MD3 直接规定的容器高度——标题 24 DIP 的行框加上下各 8 DIP 只有 40，会被撑到 56。
constexpr float kOneLineHeight = 56.0f;
constexpr float kTwoLineHeight = 72.0f;

// MD3 禁用态：文本 `on-surface` 38%，与按钮同一组 alpha。
constexpr float kDisabledContentAlpha = 0.38f;

// 行底分隔线：1 DIP 的 `outline-variant`，两端各内缩 16 DIP（与列表项的左右内边距对齐）。
constexpr float kDividerThickness = 1.0f;

// 导航项（MD3 navigation drawer / rail）：整行 56 高，选中指示器左右各内缩 12 DIP 的
// 药丸；图标在指示器内缩 16 DIP，图标与文字间距 12 DIP。窄栏项只居中画 24 DIP 图标，
// 选中指示器是 32 高、最宽 56 的小药丸。
constexpr float kNavIndicatorInset = 12.0f;
constexpr float kNavContentInset = 16.0f;
constexpr float kNavIconGap = 12.0f;
constexpr float kNavCompactWidth = 48.0f;
constexpr float kNavCompactIndicatorInset = 4.0f;
constexpr float kNavCompactIndicatorHeight = 32.0f;
constexpr float kNavCompactIndicatorMaxWidth = 56.0f;

// 列表项自己排版三档文字：标题 `body-large`、辅助文本 `body-medium`、尾部 `body-small`。
constexpr TypeScale kHeadlineScale = TypeScale::BodyLarge;
constexpr TypeScale kSupportingScale = TypeScale::BodyMedium;
constexpr TypeScale kTrailingScale = TypeScale::BodySmall;

enum class ItemStyle : int {
    List = 0,
    Navigation = 1,
    NavigationCompact = 2,
};

ItemStyle styleOf(const ListItemView& view) noexcept {
    if (view.variant == "navigation-compact") {
        return ItemStyle::NavigationCompact;
    }
    if (view.variant == "navigation") {
        return ItemStyle::Navigation;
    }
    return ItemStyle::List;
}

Rect indicatorBox(const ListItemView& view) noexcept {
    const Rect& bounds = view.bounds;
    switch (styleOf(view)) {
    case ItemStyle::Navigation:
        return Rect{bounds.x + kNavIndicatorInset, bounds.y,
                    (std::max)(bounds.width - 2.0f * kNavIndicatorInset, 0.0f), bounds.height};
    case ItemStyle::NavigationCompact: {
        const float width = (std::min)(
            kNavCompactIndicatorMaxWidth,
            (std::max)(bounds.width - 2.0f * kNavCompactIndicatorInset, 0.0f));
        const float height = (std::min)(
            kNavCompactIndicatorHeight, (std::max)(bounds.height, 0.0f));
        return Rect{bounds.x + (bounds.width - width) * 0.5f,
                    bounds.y + (bounds.height - height) * 0.5f, width, height};
    }
    case ItemStyle::List:
        break;
    }
    return bounds;
}

// MD3 的列表项外观：一整块直角行容器，左边前置槽、中间两段文字、右边尾部文本。
//
// 交互反馈不在这里重写：状态层与水波纹由 `InteractionFeedback` 提供，与按钮、芯片用的是
// 同一份令牌数学，因此同一状态下列表项与按钮的蒙版强度、时长与曲线完全一致。焦点只画
// 12% 的焦点状态层，不画外扩的焦点环——整行是通栏的，环画到行外会被列表裁掉。
class Md3ListItemVisual final : public ListItemVisual {
public:
    explicit Md3ListItemVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const ListItemView& view,
                 Size available,
                 std::optional<Size> content) override;
    Shape surface(const ListItemView& view) const override;
    void stateChanged(const ListItemView& view) override;
    void paint(PaintContext& context, const ListItemView& view) override;
    void pressed(const ListItemView& view, Point position) override;
    void released(const ListItemView& view) override;
    Rect leadingBounds(const ListItemView& view) const override;
    Color contentColor(const ListItemView& view) const override;

private:
    // 容器令牌：未选中没有容器，选中换 `secondary-container`。
    Brush resolvedBackground(const ListItemView& view) const;
    // 某一档文字的令牌：标题未选中 `on-surface`；辅助与尾部 `on-surface-variant`；
    // 选中一律 `on-secondary-container`；禁用一律 38%。
    Brush resolvedText(const ListItemView& view, ColorRole role) const;
    // 状态层与水波纹的颜色，MD3 要求与标题同色。
    Color stateLayerColor(const ListItemView& view) const;
    // 一段文字的布局；`width` 为 0 表示按自然宽度排。
    TextLayout textLayout(const ListItemView& view,
                          std::string_view text,
                          TypeScale scale,
                          const Brush& brush,
                          float width) const;
    // 尾部文本按 `body-small` 的自然宽度；没有尾部文本时为 0。
    float trailingWidth(const ListItemView& view) const;
    // 前置槽的宽度：取前置内容与 24 DIP 的较大者。
    float leadingSlotWidth(const ListItemView& view) const;
    // 行首到文字块的距离：有前置内容时是 16 + 24 + 16，没有时只有 16。
    float textStartOffset(const ListItemView& view) const;
    // 文字块到行尾的距离：尾部文本占的宽度加内边距。
    float textEndOffset(const ListItemView& view) const;

    VisualHost& host_;
    InteractionFeedback feedback_;
};

Brush Md3ListItemVisual::resolvedBackground(const ListItemView& view) const {
    // 未选中的列表项没有容器：它和列表底色是同一块。显式 `background()` 仍然优先，
    // 因此想自己画一条底色时不必等一份"选中"。
    if (!view.selected) {
        return host_.resolveVisualBackground(Brush::none());
    }
    return host_.resolveVisualBackground(
        view.theme.brush(style::ColorRole::SecondaryContainer));
}

Brush Md3ListItemVisual::resolvedText(const ListItemView& view, ColorRole role) const {
    if (!view.enabled) {
        return SolidBrush{view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha)};
    }
    const ColorRole actual = view.selected ? ColorRole::OnSecondaryContainer : role;
    return host_.resolveVisualForeground(view.theme.brush(actual));
}

Color Md3ListItemVisual::stateLayerColor(const ListItemView& view) const {
    return view.theme.color(view.selected ? ColorRole::OnSecondaryContainer
                                        : ColorRole::OnSurface);
}

Color Md3ListItemVisual::contentColor(const ListItemView& view) const {
    if (!view.enabled) {
        return view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha);
    }
    return view.theme.color(view.selected ? ColorRole::OnSecondaryContainer
                                         : ColorRole::OnSurfaceVariant);
}

TextLayout Md3ListItemVisual::textLayout(const ListItemView& view,
                                         std::string_view text,
                                         TypeScale scale,
                                         const Brush& brush,
                                         float width) const {
    const style::TypeStyle& type = view.theme.typography(scale);
    TextStyle style;
    style.font = host_.resolveVisualFont(type.font);
    style.lineHeight = type.lineHeight;
    style.letterSpacing = type.letterSpacing;
    // 一行放不下就裁掉：列表项的宽度由列表决定，文字不该把它撑宽，也不该自己折行——
    // 折行会把 56 DIP 的单行项变成多行，行高与两侧对齐全部跟着乱。
    style.wrapping = TextWrapping::NoWrap;
    style.foreground = brush;
    return TextLayout::create(text, style, width, view.dpiScale);
}

float Md3ListItemVisual::trailingWidth(const ListItemView& view) const {
    if (view.trailingText.empty()) {
        return 0.0f;
    }
    return textLayout(view, view.trailingText, kTrailingScale,
                      resolvedText(view, ColorRole::OnSurfaceVariant), 0.0f)
        .width();
}

float Md3ListItemVisual::textStartOffset(const ListItemView& view) const {
    if (styleOf(view) == ItemStyle::NavigationCompact) {
        return 0.0f;
    }
    if (styleOf(view) == ItemStyle::Navigation) {
        return kNavIndicatorInset + kNavContentInset +
               (view.hasLeading ? leadingSlotWidth(view) + kNavIconGap : 0.0f);
    }
    return view.hasLeading ? kHorizontalInset + leadingSlotWidth(view) + kTextGap
                           : kHorizontalInset;
}

float Md3ListItemVisual::leadingSlotWidth(const ListItemView& view) const {
    // 图标是 24 DIP；头像与缩略图更大，槽位跟着它长，文字仍然从槽位右侧 16 DIP 开始。
    return (std::max)(std::initializer_list<float>{kLeadingSize, view.leadingSize.width,
                                                   view.leadingSize.height});
}

float Md3ListItemVisual::textEndOffset(const ListItemView& view) const {
    const float trailing = trailingWidth(view);
    if (styleOf(view) == ItemStyle::Navigation) {
        const Rect box = indicatorBox(view);
        const float outside = (std::max)(view.bounds.right() - box.right(), 0.0f);
        return outside + kNavContentInset +
               (trailing > 0.0f ? kNavIconGap + trailing : 0.0f);
    }
    return kHorizontalInset + (trailing > 0.0f ? kTextGap + trailing : 0.0f);
}

Rect Md3ListItemVisual::leadingBounds(const ListItemView& view) const {
    const Rect& bounds = view.bounds;
    const ItemStyle style = styleOf(view);
    if (style == ItemStyle::NavigationCompact) {
        const Rect box = indicatorBox(view);
        const float size = (std::min)(leadingSlotWidth(view),
                                      (std::min)(box.width, box.height));
        return Rect{box.x + (box.width - size) * 0.5f, box.y + (box.height - size) * 0.5f,
                    size, size};
    }
    const float size = leadingSlotWidth(view);
    if (style == ItemStyle::Navigation) {
        const Rect box = indicatorBox(view);
        return Rect{box.x + kNavContentInset, box.y + (box.height - size) * 0.5f, size,
                    size};
    }
    // 槽位是竖直居中的正方形：24 DIP 的图标在 56 DIP 的行里上下各留 16 DIP。
    return Rect{bounds.x + kHorizontalInset, bounds.y + (bounds.height - size) * 0.5f, size,
                size};
}

Shape Md3ListItemVisual::surface(const ListItemView& view) const {
    const ItemStyle style = styleOf(view);
    if (style != ItemStyle::List) {
        const Rect box = indicatorBox(view);
        const float shorter = (std::max)(
            0.0f, (std::min)((std::max)(box.width, 0.0f), (std::max)(box.height, 0.0f)));
        const float radius = view.theme.cornerRadius(ShapeScale::Full, shorter);
        return rectShape(box, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                         host_.resolveVisualSmoothing(CornerSmoothing{}));
    }
    // 列表项是通栏的直角容器；显式 `cornerRadius()` 仍然覆盖它。
    return rectShape(view.bounds, host_.resolveVisualCorners(CornerRadii{}),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Size Md3ListItemVisual::measure(const ListItemView& view,
                                Size available,
                                std::optional<Size> content) {
    if (view.customBody) {
        // 自定义正文：行高由正文决定，同时保留 MD3 单行项的最小触控高度。
        const float bodyWidth = content.has_value() ? content->width : 0.0f;
        const float bodyHeight = content.has_value() ? content->height : 0.0f;
        const float limitedWidth =
            std::isfinite(available.width)
                ? (std::min)((std::max)(bodyWidth, 0.0f), (std::max)(available.width, 0.0f))
                : (std::max)(bodyWidth, 0.0f);
        return Size{limitedWidth, (std::max)(kOneLineHeight, bodyHeight)};
    }
    if (styleOf(view) == ItemStyle::NavigationCompact) {
        // 窄栏项只画居中的前置图标：不排文字、不参与宽度协商。
        return Size{kNavCompactWidth, kOneLineHeight};
    }
    // 自然宽度：两段文字各按自然宽度排一遍，取较宽的那个。
    const TextLayout headline =
        textLayout(view, view.text, kHeadlineScale, resolvedText(view, ColorRole::OnSurface),
                   0.0f);
    float naturalText = headline.width();
    float blockHeight = headline.height();
    if (!view.supportingText.empty()) {
        const TextLayout supporting =
            textLayout(view, view.supportingText, kSupportingScale,
                       resolvedText(view, ColorRole::OnSurfaceVariant), 0.0f);
        naturalText = (std::max)(naturalText, supporting.width());
        blockHeight += supporting.height();
    }
    const float insets = textStartOffset(view) + textEndOffset(view);
    // 只有被挤窄时才收文字：可用宽度有限就按可用宽度排。
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    const float room = bounded > 0.0f ? (std::max)(bounded - insets, 0.0f) : naturalText;
    const float textWidth = (std::min)(naturalText, room);

    float height = view.supportingText.empty() ? kOneLineHeight : kTwoLineHeight;
    height = (std::max)(height, blockHeight + 2.0f * kVerticalInset);
    if (content.has_value()) {
        // 前置内容比规范高度还高（头像、缩略图）时把这一行撑高。
        height = (std::max)(height, content->height + 2.0f * kVerticalInset);
    }
    return Size{insets + textWidth, height};
}

void Md3ListItemVisual::stateChanged(const ListItemView& view) {
    // 选中变化也会走到这里：对反馈来说悬停/按下/焦点没变，是一次幂等的空调用。
    feedback_.stateChanged(view.theme, view.hovered, view.pressed, view.focused);
}

void Md3ListItemVisual::pressed(const ListItemView& view, Point position) {
    (void)view;
    feedback_.pressed(position);
}

void Md3ListItemVisual::released(const ListItemView& view) {
    (void)view;
    feedback_.released();
}

void Md3ListItemVisual::paint(PaintContext& context, const ListItemView& view) {
    const ItemStyle style = styleOf(view);
    const Shape shape = surface(view);
    const Brush container = resolvedBackground(view);
    if (!container.isNone()) {
        context.drawShape(shape, container);
    }
    // 状态层与水波纹：与按钮共用同一份实现，画在容器之上、文字之下，并按容器轮廓裁剪。
    if (view.enabled) {
        const Color overlay = stateLayerColor(view);
        feedback_.paintStateLayers(context, shape, overlay);
        const Rect rippleBox = style == ItemStyle::List ? view.bounds : indicatorBox(view);
        feedback_.paintRipple(context, shape, rippleBox, overlay);
    }

    if (!view.customBody && style != ItemStyle::NavigationCompact) {
        const float textX = view.bounds.x + textStartOffset(view);
        const float textWidth =
            (std::max)(view.bounds.width - textStartOffset(view) - textEndOffset(view), 0.0f);
        if (textWidth > 0.0f) {
            const Brush headlineBrush = resolvedText(view, ColorRole::OnSurface);
            const TextLayout headline =
                textLayout(view, view.text, kHeadlineScale, headlineBrush, textWidth);
            float blockHeight = headline.height();
            std::optional<TextLayout> supporting;
            const Brush supportingBrush = resolvedText(view, ColorRole::OnSurfaceVariant);
            if (!view.supportingText.empty()) {
                supporting = textLayout(view, view.supportingText, kSupportingScale,
                                        supportingBrush, textWidth);
                blockHeight += supporting->height();
            }
            // 文字块整块竖直居中：单行项就是标题居中，两行项是"标题 + 辅助"这一组居中，
            // 两条基线因此只差一个行高，而不是各行居中挤在一起。
            const float blockY = view.bounds.y + (view.bounds.height - blockHeight) * 0.5f;
            context.drawText(headline, Point{textX, blockY}, headlineBrush);
            if (supporting.has_value()) {
                context.drawText(*supporting, Point{textX, blockY + headline.height()},
                                 supportingBrush);
            }
        }

        if (!view.trailingText.empty()) {
            const Brush trailingBrush = resolvedText(view, ColorRole::OnSurfaceVariant);
            const TextLayout trailing =
                textLayout(view, view.trailingText, kTrailingScale, trailingBrush, 0.0f);
            const float trailingRight =
                style == ItemStyle::Navigation
                    ? indicatorBox(view).right() - kNavContentInset
                    : view.bounds.right() - kHorizontalInset;
            const Point origin{trailingRight - trailing.width(),
                               view.bounds.y + (view.bounds.height - trailing.height()) * 0.5f};
            context.drawText(trailing, origin, trailingBrush);
        }
    }

    if (view.showDivider && style == ItemStyle::List) {
        // 行底分隔线：1 DIP 的 `outline-variant`，两端各内缩 16 DIP，画在行**内部**
        // 因此不占高度——任何项布局都不必为它留空隙。
        const Rect line{view.bounds.x + kHorizontalInset,
                        view.bounds.bottom() - kDividerThickness,
                        (std::max)(view.bounds.width - 2.0f * kHorizontalInset, 0.0f),
                        kDividerThickness};
        if (line.width > 0.0f) {
            context.drawShape(rectShape(line, CornerRadii{}, CornerSmoothing{}),
                              view.theme.brush(style::ColorRole::OutlineVariant));
        }
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ListItemVisual> createListItemVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ListItemVisual>(host);
}

} // namespace jewel::style
