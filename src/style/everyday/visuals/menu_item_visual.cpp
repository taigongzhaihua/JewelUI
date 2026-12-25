#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <optional>
#include <string_view>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 菜单项（设计 10 §6.3）：最小高 32、水平内距 8、圆角 5、图标列 20、
// 快捷键间距 24。Rest 透明；hover 或键盘高亮中性状态层；pressed 加深；checked 显示
// 对勾；禁用使用禁用内容色；子菜单打开时父项保持高亮（由 `active` 表达）。
constexpr float kMinHeight = 32.0f;
constexpr float kHorizontalPadding = 8.0f;
constexpr float kVerticalPadding = 4.0f;
constexpr float kCornerRadius = 5.0f;
constexpr float kIconColumn = 20.0f;
constexpr float kIconSize = 16.0f;
constexpr float kGap = 8.0f;
constexpr float kShortcutGap = 24.0f;
constexpr float kTrailingIconSize = 16.0f;
constexpr float kArrowSize = 12.0f;
constexpr float kCheckSize = 14.0f;
constexpr float kHeadingHeight = 32.0f;
constexpr float kHeadingPaddingX = 8.0f;
constexpr float kSeparatorHeight = 8.0f;
constexpr float kSeparatorThickness = 1.0f;
constexpr float kSeparatorInset = 8.0f;
// 分组间隙槽：前组底部内边距 4 + 组间可见间隙 2 + 后组顶部内边距 4。
constexpr float kGapHeight = 10.0f;

enum class Mode : int {
    Item = 0,
    ItemWithIcon = 1,
    Check = 2,
    Radio = 3,
};

Mode modeOf(const MenuItemView& view) noexcept {
    if (view.mark == MenuMark::Check) {
        return Mode::Check;
    }
    if (view.mark == MenuMark::Radio) {
        return Mode::Radio;
    }
    if (view.iconsPresent || !view.icon.isEmpty()) {
        return Mode::ItemWithIcon;
    }
    return Mode::Item;
}

bool reservesLeadingSlot(const MenuItemView& view) noexcept {
    return view.marksPresent || view.iconsPresent || view.mark != MenuMark::None ||
           !view.icon.isEmpty();
}

void paintSvg(PaintContext& context,
              const SvgDocument& document,
              const Rect& box,
              float size,
              Color tint) {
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

class EverydayMenuItemVisual final : public MenuItemVisual {
public:
    explicit EverydayMenuItemVisual(VisualHost& host) : host_(host) {}

    Size measure(const MenuItemView& view, Size available) override;
    void paint(PaintContext& context, const MenuItemView& view) override;

private:
    float leadingWidth(const MenuItemView& view) const noexcept;
    float trailingWidth(const MenuItemView& view) const noexcept;
    TextLayout layout(const MenuItemView& view,
                      std::string_view text,
                      TypeScale scale,
                      float width,
                      const Brush& brush) const;
    Color foreground(const MenuItemView& view, bool strong) const;
    void paintMark(PaintContext& context, const MenuItemView& view, const Rect& slot) const;

    VisualHost& host_;
};

float EverydayMenuItemVisual::leadingWidth(const MenuItemView& view) const noexcept {
    return reservesLeadingSlot(view) ? kIconColumn + kGap : 0.0f;
}

float EverydayMenuItemVisual::trailingWidth(const MenuItemView& view) const noexcept {
    float width = 0.0f;
    if (!view.shortcut.empty()) {
        width += kShortcutGap;
    }
    if (view.trailingIconsPresent || !view.trailingIcon.isEmpty()) {
        width += kTrailingIconSize + kGap;
    }
    if (view.submenusPresent || view.submenu) {
        width += kArrowSize + kGap;
    }
    return width;
}

TextLayout EverydayMenuItemVisual::layout(const MenuItemView& view,
                                          std::string_view text,
                                          TypeScale scale,
                                          float width,
                                          const Brush& brush) const {
    TextStyle style = detail::textStyle(host_, view.theme, scale, brush);
    style.wrapping = TextWrapping::NoWrap;
    return TextLayout::create(text, style, width, view.dpiScale);
}

Color EverydayMenuItemVisual::foreground(const MenuItemView& view, bool strong) const {
    if (!view.enabled) {
        return detail::disabledText(view.theme);
    }
    if (view.selected) {
        return view.theme.color(ColorRole::OnPrimaryContainer);
    }
    return view.theme.color(strong ? ColorRole::OnSurface : ColorRole::OnSurfaceVariant);
}

void EverydayMenuItemVisual::paintMark(PaintContext& context,
                                       const MenuItemView& view,
                                       const Rect& slot) const {
    const Color tint = foreground(view, true);
    if (view.mark == MenuMark::Check) {
        StrokeStyle stroke;
        stroke.width = 2.0f;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = SolidBrush{tint};
        const float y = slot.y + (slot.height - kCheckSize) * 0.5f;
        context.drawShape(detail::checkMarkPath(Point{slot.x + (slot.width - kCheckSize) * 0.5f,
                                                      y},
                                                kCheckSize),
                          Brush::none(), stroke);
        return;
    }
    if (view.mark == MenuMark::Radio) {
        const float size = 8.0f;
        const Rect dot{slot.x + (slot.width - size) * 0.5f,
                       slot.y + (slot.height - size) * 0.5f, size, size};
        context.drawShape(detail::roundedRect(host_, dot, size * 0.5f), SolidBrush{tint});
    }
}

Size EverydayMenuItemVisual::measure(const MenuItemView& view, Size available) {
    if (view.kind == MenuItemKind::Separator) {
        return Size{0.0f, kSeparatorHeight};
    }
    if (view.kind == MenuItemKind::Gap) {
        return Size{0.0f, kGapHeight};
    }
    if (view.kind == MenuItemKind::Heading) {
        const TextLayout title =
            layout(view, view.label, TypeScale::BodyMedium, 0.0f,
                   SolidBrush{view.theme.color(ColorRole::OnSurfaceVariant)});
        float width = 2.0f * kHeadingPaddingX + title.width();
        if (std::isfinite(available.width)) {
            width = (std::min)(width, (std::max)(available.width, 0.0f));
        }
        return Size{width, (std::max)(kHeadingHeight, title.height())};
    }
    const TextLayout natural =
        layout(view, view.label, TypeScale::BodyMedium, 0.0f, SolidBrush{foreground(view, true)});
    float width = 2.0f * kHorizontalPadding + leadingWidth(view) + natural.width();
    if (!view.shortcut.empty()) {
        const TextLayout shortcut = layout(view, view.shortcut, TypeScale::BodySmall, 0.0f,
                                           SolidBrush{foreground(view, false)});
        width += kShortcutGap + shortcut.width();
    }
    if (!view.badge.empty()) {
        const TextLayout badge = layout(view, view.badge, TypeScale::LabelSmall, 0.0f,
                                        SolidBrush{foreground(view, false)});
        width += kGap + badge.width() + 10.0f;
    }
    width += trailingWidth(view);
    if (std::isfinite(available.width)) {
        width = (std::min)(width, (std::max)(available.width, 0.0f));
    }
    float height = kMinHeight;
    if (!view.supportingText.empty()) {
        const TextLayout supporting = layout(view, view.supportingText, TypeScale::BodySmall,
                                             0.0f, SolidBrush{foreground(view, false)});
        height = (std::max)(height, natural.height() + supporting.height() + 2.0f * kVerticalPadding);
    }
    return Size{width, height};
}

void EverydayMenuItemVisual::paint(PaintContext& context, const MenuItemView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    if (view.kind == MenuItemKind::Gap) {
        return;
    }
    if (view.kind == MenuItemKind::Separator) {
        const float width = (std::max)(bounds.width - 2.0f * kSeparatorInset, 0.0f);
        const Rect line{bounds.x + kSeparatorInset,
                        bounds.y + (bounds.height - kSeparatorThickness) * 0.5f, width,
                        kSeparatorThickness};
        if (line.width > 0.0f) {
            context.drawShape(rectShape(line),
                              SolidBrush{theme.color(ColorRole::OutlineVariant)});
        }
        return;
    }
    if (view.kind == MenuItemKind::Heading) {
        const Color titleColor =
            view.enabled ? theme.color(ColorRole::OnSurfaceVariant) : detail::disabledText(theme);
        const float textWidth = (std::max)(bounds.width - 2.0f * kHeadingPaddingX, 1.0f);
        const TextLayout title =
            layout(view, view.label, TypeScale::BodyMedium, textWidth, SolidBrush{titleColor});
        context.drawText(title,
                         Point{bounds.x + kHeadingPaddingX,
                               bounds.y + (bounds.height - title.height()) * 0.5f},
                         SolidBrush{titleColor});
        return;
    }
    const Shape row = detail::roundedRect(host_, bounds, kCornerRadius);
    if (view.selected) {
        if (!view.enabled) {
            const Brush fill =
                host_.resolveVisualBackground(SolidBrush{detail::disabledBackground(theme)});
            if (!fill.isNone()) {
                context.drawShape(row, fill);
            }
        } else {
            detail::paintContainer(context, host_, theme, row);
        }
    }
    if (view.active && view.enabled) {
        const float alpha =
            detail::isDark(theme) ? detail::kPressAlphaDark : detail::kPressAlphaLight;
        const ColorRole overlay =
            view.selected ? ColorRole::OnPrimaryContainer : ColorRole::OnSurface;
        context.drawShape(row, SolidBrush{theme.color(overlay).withAlpha(alpha)});
    }
    if (view.focused && view.focusVisible) {
        const Shape ring = detail::roundedRect(host_, bounds, kCornerRadius);
        StrokeStyle stroke;
        stroke.width = detail::kFocusWidth;
        stroke.offset = detail::kFocusGap + detail::kFocusWidth * 0.5f;
        stroke.brush = SolidBrush{theme.color(ColorRole::Primary)};
        context.drawShape(ring, Brush::none(), stroke);
    }

    float x = bounds.x + kHorizontalPadding;
    const float contentHeight = bounds.height;
    if (reservesLeadingSlot(view)) {
        const Rect slot{x, bounds.y + (contentHeight - kIconColumn) * 0.5f, kIconColumn,
                        kIconColumn};
        const Mode mode = modeOf(view);
        if (mode == Mode::Check || mode == Mode::Radio) {
            paintMark(context, view, slot);
        } else if (!view.icon.isEmpty()) {
            paintSvg(context, view.icon, slot, kIconSize, foreground(view, false));
        }
        x += kIconColumn + kGap;
    }

    const float trailing = trailingWidth(view);
    float textRight = bounds.right() - kHorizontalPadding;
    if (!view.shortcut.empty()) {
        const TextLayout shortcut = layout(view, view.shortcut, TypeScale::BodySmall, 0.0f,
                                           SolidBrush{foreground(view, false)});
        const float shortcutRight = textRight;
        context.drawText(shortcut,
                         Point{shortcutRight - shortcut.width(),
                               bounds.y + (contentHeight - shortcut.height()) * 0.5f},
                         SolidBrush{foreground(view, false)});
        textRight = shortcutRight - kShortcutGap;
    }
    if (view.submenusPresent || view.submenu) {
        const Rect arrowBox{textRight - kArrowSize, bounds.y + (contentHeight - kArrowSize) * 0.5f,
                            kArrowSize, kArrowSize};
        detail::drawChevron(context, arrowBox, kArrowSize * 0.5f, detail::ChevronDirection::Right,
                            foreground(view, false), 1.5f);
        textRight -= kArrowSize + kGap;
    }
    if (view.trailingIconsPresent || !view.trailingIcon.isEmpty()) {
        const Rect iconBox{textRight - kTrailingIconSize,
                           bounds.y + (contentHeight - kTrailingIconSize) * 0.5f,
                           kTrailingIconSize, kTrailingIconSize};
        paintSvg(context, view.trailingIcon, iconBox, kTrailingIconSize, foreground(view, false));
        textRight -= kTrailingIconSize + kGap;
    }
    (void)trailing;

    const float textWidth = (std::max)(textRight - x, 0.0f);
    if (textWidth > 0.0f) {
        const Brush strong = SolidBrush{foreground(view, true)};
        const TextLayout label =
            layout(view, view.label, TypeScale::BodyMedium, textWidth, strong);
        float textY = bounds.y + (contentHeight - label.height()) * 0.5f;
        if (!view.supportingText.empty()) {
            const TextLayout supporting = layout(view, view.supportingText, TypeScale::BodySmall,
                                                 textWidth,
                                                 SolidBrush{foreground(view, false)});
            const float blockHeight = label.height() + supporting.height();
            textY = bounds.y + (contentHeight - blockHeight) * 0.5f;
            context.drawText(supporting, Point{x, textY + label.height()},
                             SolidBrush{foreground(view, false)});
        }
        context.drawText(label, Point{x, textY}, strong);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<MenuItemVisual> createMenuItemVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayMenuItemVisual>(host);
}

} // namespace jewel::style
