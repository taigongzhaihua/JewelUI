#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

#include "check_mark.hpp"

namespace jewel::style::md3 {
namespace {

// M3 Expressive 竖向菜单项：行槽 48 DIP（内部形状高 44 DIP，上下各留 2 DIP）、
// 分组标题 32 DIP、分隔槽 8 DIP（中间画 1 DIP 线）；分组间隙槽把前一组底部 2 DIP
// 内边距、组间 2 DIP 间隙与后一组顶部 2 DIP 内边距一起算进来。
constexpr float kItemSlotHeight = 48.0f;
constexpr float kItemShapeInset = 2.0f;
constexpr float kHeadingHeight = 32.0f;
constexpr float kHeadingPaddingX = 14.0f;
constexpr float kSeparatorHeight = 8.0f;
constexpr float kSeparatorThickness = 1.0f;
constexpr float kSeparatorInset = 12.0f;
constexpr float kGapHeight = 6.0f;
// 形状内左右各 12 DIP：形状本身离卡片边 4 DIP，文字因此离卡片边 16 DIP。
constexpr float kItemPaddingX = 12.0f;
// 行首图标/标记与行尾箭头都占 20 DIP，元素之间留 12 DIP。
constexpr float kLeadingSlot = 20.0f;
constexpr float kTrailingSlot = 20.0f;
constexpr float kElementGap = 12.0f;
constexpr float kIconSize = 20.0f;
// 徽标是 16 DIP 高的大徽标：最小宽 16 DIP、文字左右各 4 DIP 内边距、两端全圆角。
constexpr float kBadgeHeight = 16.0f;
constexpr float kBadgePaddingX = 4.0f;
constexpr float kBadgeMinWidth = 16.0f;
// 对勾与单选点的尺寸：都在 20 DIP 的标记槽里居中。
constexpr float kCheckSize = 16.0f;
constexpr float kCheckStroke = 2.0f;
constexpr float kRadioDot = 8.0f;
// 子菜单箭头：一个朝右的折线，画在行尾 20 DIP 的槽里。
constexpr float kChevronWidth = 5.0f;
constexpr float kChevronHeight = 10.0f;
constexpr float kChevronStroke = 2.0f;
// 悬停/当前行 8% 状态层、焦点行 10% 状态层，禁用内容 38% 透明度；焦点环 3 DIP。
constexpr float kStateAlpha = 0.08f;
constexpr float kFocusStateAlpha = 0.10f;
constexpr float kDisabledAlpha = 0.38f;
constexpr float kFocusRingWidth = 3.0f;
// 焦点环沿行形状外扩 1 DIP 留白再描 3 DIP：外缘正好贴到卡片边（行形状本身已内缩 4 DIP）。
constexpr float kFocusRingGap = 1.0f;

float blockExtent(MenuItemKind kind) {
    if (kind == MenuItemKind::Separator) {
        return kSeparatorHeight;
    }
    if (kind == MenuItemKind::Gap) {
        return kGapHeight;
    }
    return kind == MenuItemKind::Heading ? kHeadingHeight : kItemSlotHeight;
}

float leadingSlot(const MenuItemView& view) {
    if (view.iconsPresent || view.marksPresent) {
        return kLeadingSlot + kElementGap;
    }
    return 0.0f;
}

bool isSelected(const MenuItemView& view) { return view.mark != MenuMark::None; }

ColorRole contentRole(const MenuItemView& view, ColorRole unselected) {
    return isSelected(view) ? ColorRole::OnTertiaryContainer : unselected;
}

CornerRadii itemCorners(const MenuItemView& view) {
    const float outer = view.theme.cornerRadius(ShapeScale::Medium);
    if (isSelected(view)) {
        return CornerRadii::uniform(outer);
    }
    const float inner = view.theme.cornerRadius(ShapeScale::ExtraSmall);
    CornerRadii corners = CornerRadii::uniform(inner);
    // 只有整列最上/最下项贴近菜单外圆角；Gap 侧边是内部边界，保持小圆角与容器间隙一致。
    if (view.firstInMenu) {
        corners.topLeft = outer;
        corners.topRight = outer;
    }
    if (view.lastInMenu) {
        corners.bottomLeft = outer;
        corners.bottomRight = outer;
    }
    return corners;
}

PathShape circleShape(Point centre, float radius) {
    PathFigure figure;
    figure.startPoint = Point{centre.x - radius, centre.y};
    figure.isClosed = true;
    figure.segments = {
        ArcSegment{.point = Point{centre.x + radius, centre.y},
                   .size = Size{radius, radius},
                   .rotationAngle = 0.0f,
                   .isLargeArc = false,
                   .sweepDirection = SweepDirection::Clockwise},
        ArcSegment{.point = Point{centre.x - radius, centre.y},
                   .size = Size{radius, radius},
                   .rotationAngle = 0.0f,
                   .isLargeArc = false,
                   .sweepDirection = SweepDirection::Clockwise},
    };
    PathShape shape;
    shape.figures = {figure};
    return shape;
}

PathShape chevronShape(Point origin) {
    PathFigure figure;
    figure.startPoint = origin;
    figure.segments = {
        LineSegment{.point = Point{origin.x + kChevronWidth, origin.y + kChevronHeight * 0.5f}},
        LineSegment{.point = Point{origin.x, origin.y + kChevronHeight}},
    };
    PathShape shape;
    shape.figures = {figure};
    return shape;
}

} // namespace

// 菜单项的 MD3 外观：一行文字、右侧快捷键、行首标记或图标、行尾箭头与高亮状态层。
class Md3MenuItemVisual final : public MenuItemVisual {
public:
    explicit Md3MenuItemVisual(VisualHost& host) : host_(host) {}

    Size measure(const MenuItemView& view, Size available) override;
    void paint(PaintContext& context, const MenuItemView& view) override;

private:
    TextLayout layout(const MenuItemView& view, std::string_view text, TypeScale scale,
                      float width, ColorRole role = ColorRole::OnSurface) const;
    Brush textBrush(const MenuItemView& view, ColorRole role) const;
    float badgeWidth(const MenuItemView& view) const;
    float trailingWidth(const MenuItemView& view) const;
    void paintMark(PaintContext& context, const MenuItemView& view, const Rect& slot) const;
    void paintSvgIcon(PaintContext& context, const MenuItemView& view, const SvgDocument& icon,
                      const Rect& slot, ColorRole role) const;
    void paintBadge(PaintContext& context, const MenuItemView& view, float centreY, float x,
                    float width) const;
    void paintFocusRing(PaintContext& context, const MenuItemView& view, const Rect& shape,
                        CornerRadii corners) const;

    VisualHost& host_;
};

Brush Md3MenuItemVisual::textBrush(const MenuItemView& view, ColorRole role) const {
    if (view.enabled) {
        return view.theme.brush(role);
    }
    const Color color = view.theme.color(role);
    return SolidBrush{color.withAlpha(kDisabledAlpha)};
}

TextLayout Md3MenuItemVisual::layout(const MenuItemView& view, std::string_view text,
                                     TypeScale scale, float width, ColorRole role) const {
    const style::TypeStyle& type = view.theme.typography(scale);
    TextStyle style;
    style.font = host_.resolveVisualFont(type.font);
    style.lineHeight = type.lineHeight;
    style.letterSpacing = type.letterSpacing;
    // 菜单不折行：每一行都是一句话，一行宽了就靠菜单整体的宽度上限说话。
    style.wrapping = TextWrapping::NoWrap;
    style.foreground = textBrush(view, role);
    return TextLayout::create(text, style, width, view.dpiScale);
}

float Md3MenuItemVisual::badgeWidth(const MenuItemView& view) const {
    if (view.badge.empty()) {
        return 0.0f;
    }
    const float text = layout(view, view.badge, TypeScale::LabelSmall, 0.0f,
                              ColorRole::OnPrimaryContainer)
                           .width();
    return (std::max)(kBadgeMinWidth, text + 2.0f * kBadgePaddingX);
}

float Md3MenuItemVisual::trailingWidth(const MenuItemView& view) const {
    float total = 0.0f;
    int count = 0;
    if (!view.badge.empty()) {
        total += badgeWidth(view);
        ++count;
    }
    if (!view.shortcut.empty()) {
        total += layout(view, view.shortcut, TypeScale::LabelLarge, 0.0f,
                        contentRole(view, ColorRole::OnSurfaceVariant))
                     .width();
        ++count;
    }
    if (view.trailingIconsPresent || !view.trailingIcon.isEmpty()) {
        total += kTrailingSlot;
        ++count;
    }
    if (view.submenusPresent || view.submenu) {
        total += kTrailingSlot;
        ++count;
    }
    // 尾部每个元素与左侧内容之间都留一个同样的间隔（标签→徽标→快捷键→图标→箭头）。
    return total + static_cast<float>(count) * kElementGap;
}

Size Md3MenuItemVisual::measure(const MenuItemView& view, Size available) {
    (void)available;
    const float height = blockExtent(view.kind);
    if (view.kind == MenuItemKind::Separator || view.kind == MenuItemKind::Gap) {
        return Size{0.0f, height};
    }
    if (view.kind == MenuItemKind::Heading) {
        // 分组标题与普通行的文字左缘对齐（行槽比卡片内缩 2 DIP，再留 14 DIP）。
        const float line =
            2.0f * kHeadingPaddingX +
            layout(view, view.label, TypeScale::LabelLarge, 0.0f, ColorRole::OnSurfaceVariant)
                .width();
        return Size{line, height};
    }
    const ColorRole labelRole = contentRole(view, ColorRole::OnSurface);
    float block = layout(view, view.label, TypeScale::LabelLarge, 0.0f, labelRole).width();
    if (!view.supportingText.empty()) {
        const float supporting =
            layout(view, view.supportingText, TypeScale::BodySmall, 0.0f,
                   contentRole(view, ColorRole::OnSurfaceVariant))
                .width();
        block = (std::max)(block, supporting);
    }
    const float line = 2.0f * kItemShapeInset + 2.0f * kItemPaddingX + leadingSlot(view) + block +
                       trailingWidth(view);
    return Size{line, height};
}

void Md3MenuItemVisual::paint(PaintContext& context, const MenuItemView& view) {
    const Rect row = view.bounds;
    if (!(row.width > 0.0f) || !(row.height > 0.0f)) {
        return;
    }
    if (view.kind == MenuItemKind::Gap) {
        return;
    }
    if (view.kind == MenuItemKind::Separator) {
        const float width = (std::max)(row.width - 2.0f * kSeparatorInset, 0.0f);
        const Rect line{row.x + kSeparatorInset,
                        row.y + (row.height - kSeparatorThickness) * 0.5f, width,
                        kSeparatorThickness};
        if (line.width > 0.0f) {
            context.drawShape(
                rectShape(line, host_.resolveVisualCorners(CornerRadii{}),
                          host_.resolveVisualSmoothing(CornerSmoothing{})),
                host_.resolveVisualBackground(view.theme.brush(ColorRole::OutlineVariant)));
        }
        return;
    }
    if (view.kind == MenuItemKind::Heading) {
        const float width = (std::max)(row.width - 2.0f * kHeadingPaddingX, 1.0f);
        const TextLayout title =
            layout(view, view.label, TypeScale::LabelLarge, width, ColorRole::OnSurfaceVariant);
        context.drawText(
            title,
            Point{row.x + kHeadingPaddingX, row.y + (row.height - title.height()) * 0.5f},
            textBrush(view, ColorRole::OnSurfaceVariant));
        return;
    }

    const Rect shape = Rect{row.x + kItemShapeInset, row.y + kItemShapeInset,
                            (std::max)(row.width - 2.0f * kItemShapeInset, 0.0f),
                            (std::max)(row.height - 2.0f * kItemShapeInset, 0.0f)};
    if (!(shape.width > 0.0f) || !(shape.height > 0.0f)) {
        return;
    }
    const bool selected = isSelected(view);
    const CornerRadii corners = itemCorners(view);
    const CornerSmoothing smoothing = host_.resolveVisualSmoothing(CornerSmoothing{});
    // 选中行是 12 DIP 药丸；普通状态层用 4 DIP 小圆角，组内首尾项的外侧角同心放大。
    if (selected) {
        const Shape selectedShape =
            rectShape(shape, host_.resolveVisualCorners(corners), smoothing);
        context.drawShape(
            selectedShape,
            host_.resolveVisualBackground(view.theme.brush(ColorRole::TertiaryContainer)));
    }
    const bool keyboardFocused = view.focused && view.focusVisible;
    if ((view.active || view.focused) && view.enabled) {
        const Shape stateShape =
            rectShape(shape, host_.resolveVisualCorners(corners), smoothing);
        const ColorRole overlayRole =
            selected ? ColorRole::OnTertiaryContainer : ColorRole::OnSurface;
        const Color overlay = view.theme.color(overlayRole)
                                  .withAlpha(keyboardFocused ? kFocusStateAlpha : kStateAlpha);
        context.drawShape(stateShape, host_.resolveVisualBackground(SolidBrush{overlay}));
    }

    const ColorRole trailingRole = contentRole(view, ColorRole::OnSurfaceVariant);
    const float leading = leadingSlot(view);
    if (leading > 0.0f) {
        // 同一条行首槽只画一样：标记（状态）优先于图标（装饰）。
        const Rect slot{shape.x + kItemPaddingX, shape.y + (shape.height - kLeadingSlot) * 0.5f,
                        kLeadingSlot, kLeadingSlot};
        if (selected) {
            paintMark(context, view, slot);
        } else {
            paintSvgIcon(context, view, view.icon, slot, trailingRole);
        }
    }

    const float trailing = trailingWidth(view);
    const float width = (std::max)(shape.width - 2.0f * kItemPaddingX - leading - trailing, 1.0f);
    const ColorRole labelRole = contentRole(view, ColorRole::OnSurface);
    const ColorRole supportingRole = contentRole(view, ColorRole::OnSurfaceVariant);
    const TextLayout label = layout(view, view.label, TypeScale::LabelLarge, width, labelRole);
    std::optional<TextLayout> supporting;
    float supportingHeight = 0.0f;
    if (!view.supportingText.empty()) {
        supporting = layout(view, view.supportingText, TypeScale::BodySmall, width,
                            supportingRole);
        supportingHeight = supporting->height();
    }
    const float blockHeight = label.height() + supportingHeight;
    const float blockY = shape.y + (shape.height - blockHeight) * 0.5f;
    const float centreY = shape.y + shape.height * 0.5f;
    const float textX = shape.x + kItemPaddingX + leading;
    context.drawText(label, Point{textX, blockY}, textBrush(view, labelRole));
    if (supporting.has_value()) {
        context.drawText(*supporting, Point{textX, blockY + label.height()},
                         textBrush(view, supportingRole));
    }

    const bool reserveChevron = view.submenusPresent || view.submenu;
    const bool reserveTrailingIcon = view.trailingIconsPresent || !view.trailingIcon.isEmpty();
    float cursor = shape.x + shape.width - kItemPaddingX;
    float chevronX = 0.0f;
    float trailingIconX = 0.0f;
    if (reserveChevron) {
        cursor -= kTrailingSlot;
        chevronX = cursor;
        cursor -= kElementGap;
    }
    if (reserveTrailingIcon) {
        cursor -= kTrailingSlot;
        trailingIconX = cursor;
        cursor -= kElementGap;
    }
    float shortcutX = 0.0f;
    if (!view.shortcut.empty()) {
        const TextLayout shortcut =
            layout(view, view.shortcut, TypeScale::LabelLarge, 0.0f, trailingRole);
        cursor -= shortcut.width();
        shortcutX = cursor;
        cursor -= kElementGap;
        context.drawText(shortcut,
                         Point{shortcutX, shape.y + (shape.height - shortcut.height()) * 0.5f},
                         textBrush(view, trailingRole));
    }
    if (!view.badge.empty()) {
        const float widthValue = badgeWidth(view);
        cursor -= widthValue;
        paintBadge(context, view, centreY, cursor, widthValue);
        cursor -= kElementGap;
    }
    (void)cursor;
    if (reserveTrailingIcon && !view.trailingIcon.isEmpty()) {
        const Rect slot{trailingIconX, shape.y + (shape.height - kTrailingSlot) * 0.5f,
                        kTrailingSlot, kTrailingSlot};
        paintSvgIcon(context, view, view.trailingIcon, slot, trailingRole);
    }
    if (view.submenu) {
        StrokeStyle stroke;
        stroke.width = kChevronStroke;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = textBrush(view, trailingRole);
        const Point tip{chevronX + (kTrailingSlot - kChevronWidth) * 0.5f,
                        centreY - kChevronHeight * 0.5f};
        context.drawShape(chevronShape(tip), Brush::none(), stroke);
    }
    if (keyboardFocused && view.enabled) {
        paintFocusRing(context, view, shape, corners);
    }
}

void Md3MenuItemVisual::paintMark(PaintContext& context, const MenuItemView& view,
                                  const Rect& slot) const {
    const float centre = slot.y + slot.height * 0.5f;
    const Brush brush = textBrush(view, ColorRole::OnTertiaryContainer);
    if (view.mark == MenuMark::Check) {
        // 对勾是路径（与芯片、复选框同一份 `checkMarkPath`），不是字符：字形会随字体
        // 变形，而这条线的形状属于设计语言。
        StrokeStyle stroke;
        stroke.width = kCheckStroke;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = brush;
        context.drawShape(
            checkMarkPath(Point{slot.x + (slot.width - kCheckSize) * 0.5f,
                                centre - kCheckSize * 0.5f},
                          kCheckSize),
            Brush::none(), stroke);
        return;
    }
    // 单选点：两段半圆弧拼成的整圆，实心填充，画在标记槽里居中。
    const Point centrePoint{slot.x + slot.width * 0.5f, centre};
    context.drawShape(circleShape(centrePoint, kRadioDot * 0.5f), brush);
}

void Md3MenuItemVisual::paintSvgIcon(PaintContext& context, const MenuItemView& view,
                                     const SvgDocument& icon, const Rect& slot,
                                     ColorRole role) const {
    if (icon.isEmpty()) {
        return;
    }
    // `currentColor` 跟着行的文字色走；禁用态由下面的整体不透明度压下去，这里不再改
    // 颜色（两处都压一次会淡到看不清）。
    const Color tint = view.theme.color(role);
    const float box = (std::min)(kIconSize, (std::min)(slot.width, slot.height));
    const Rect target{slot.x + (slot.width - box) * 0.5f,
                      slot.y + (slot.height - box) * 0.5f, box, box};
    const Transform2D transform =
        icon.placement(Size{box, box}, SvgAspectRatio{SvgAlign::MidMid, false})
            .then(Transform2D::translation(Point{target.x, target.y}));
    for (const SvgShape& shape : icon.toShapes(SvgPalette{.currentColor = tint})) {
        const Shape geometry = shape.shape.transformed(transform);
        if (geometry.isEmpty()) {
            continue;
        }
        Brush fill = shape.fill;
        StrokeStyle stroke = shape.stroke;
        // 禁用态按整体不透明度压下去，而不是改颜色：多色图标也一起变淡。
        const float opacity = shape.opacity * (view.enabled ? 1.0f : kDisabledAlpha);
        if (opacity < 1.0f) {
            fill = fill.withOpacity(opacity);
            if (!stroke.isEmpty()) {
                stroke.brush = stroke.brush.withOpacity(opacity);
            }
        }
        const Shape clip = shape.clip.isEmpty() ? Shape{} : shape.clip.transformed(transform);
        if (!clip.isEmpty()) {
            context.pushClip(clip);
        }
        context.drawShape(geometry, fill, stroke);
        if (!clip.isEmpty()) {
            context.popClip();
        }
    }
}

void Md3MenuItemVisual::paintBadge(PaintContext& context, const MenuItemView& view,
                                   float centreY, float x, float width) const {
    const Rect badge{x, centreY - kBadgeHeight * 0.5f, width, kBadgeHeight};
    const float radius = view.theme.cornerRadius(ShapeScale::Full, kBadgeHeight);
    const Shape pill =
        rectShape(badge, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                  host_.resolveVisualSmoothing(CornerSmoothing{}));
    Color background = view.theme.color(ColorRole::PrimaryContainer);
    if (!view.enabled) {
        background = background.withAlpha(kDisabledAlpha);
    }
    context.drawShape(pill, host_.resolveVisualBackground(SolidBrush{background}));
    const TextLayout text =
        layout(view, view.badge, TypeScale::LabelSmall, 0.0f, ColorRole::OnPrimaryContainer);
    context.drawText(text,
                     Point{badge.x + (badge.width - text.width()) * 0.5f,
                           badge.y + (badge.height - text.height()) * 0.5f},
                     textBrush(view, ColorRole::OnPrimaryContainer));
}

void Md3MenuItemVisual::paintFocusRing(PaintContext& context, const MenuItemView& view,
                                       const Rect& shape, CornerRadii corners) const {
    // 焦点环沿菜单项自身轮廓外扩，而不是套一个固定的圆角矩形；外扩量包含 1 DIP
    // 留白与 3 DIP 描边（描边居中，所以几何扩 `留白 + 半个线宽`），外缘正好贴到卡片边。
    const float expansion = kFocusRingGap + kFocusRingWidth * 0.5f;
    const Rect ring{shape.x - expansion, shape.y - expansion, shape.width + 2.0f * expansion,
                    shape.height + 2.0f * expansion};
    if (!(ring.width > 0.0f) || !(ring.height > 0.0f)) {
        return;
    }
    corners.topLeft += expansion;
    corners.topRight += expansion;
    corners.bottomRight += expansion;
    corners.bottomLeft += expansion;
    const Shape outline =
        rectShape(ring, host_.resolveVisualCorners(corners),
                  host_.resolveVisualSmoothing(CornerSmoothing{}));
    StrokeStyle stroke;
    stroke.width = kFocusRingWidth;
    stroke.brush = view.theme.brush(ColorRole::Secondary);
    context.drawShape(outline, Brush::none(), stroke);
}

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<MenuItemVisual> createMenuItemVisual(VisualHost& host) {
    return std::make_unique<md3::Md3MenuItemVisual>(host);
}

} // namespace jewel::style
