#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>
#include <string>

#include "check_mark.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 菜单项（m3.material.io）：普通行高 48、分组标题 32、分隔线 9。
constexpr float kItemHeight = 48.0f;
constexpr float kSeparatorExtent = 9.0f;
constexpr float kSeparatorThickness = 1.0f;
constexpr float kHeadingExtent = 32.0f;
// 行内左右各 12 DIP：行比卡片内缩 8 DIP，文字因此离容器边 20 DIP。
constexpr float kItemPaddingX = 12.0f;
// 标记槽：只要菜单里有带标记的行，所有行都留出同样宽的一条，文字才不会一行一个缩进。
constexpr float kMarkSlot = 20.0f;
constexpr float kMarkGap = 4.0f;
// 行首图标槽：与标记共用同一条槽（一行画得下一样）。图标本身画成 20 DIP，在 24 DIP
// 的槽里居中——再大就会顶到行高，再小就跟 16 DIP 的对勾不成比例。
constexpr float kIconSlot = 24.0f;
constexpr float kIconGap = 8.0f;
constexpr float kIconSize = 20.0f;
// 对勾与单选点的尺寸：都在标记槽里居中。
constexpr float kCheckSize = 16.0f;
constexpr float kCheckStroke = 2.0f;
constexpr float kRadioDot = 8.0f;
// 文字与右侧快捷键之间的最小间隙。
constexpr float kShortcutGap = 24.0f;
// 子菜单箭头：一个朝右的折线，画在行尾。带箭头的行多了这条槽，快捷键因此整体左移，
// 各行才对得齐（与标记槽同一个道理）。
constexpr float kChevronWidth = 5.0f;
constexpr float kChevronHeight = 10.0f;
constexpr float kChevronStroke = 2.0f;
constexpr float kChevronGap = 8.0f;
// 高亮行的状态层强度（MD3 的悬停蒙版）与禁用行的内容透明度（38%）。
constexpr float kHighlightAlpha = 0.08f;
constexpr float kDisabledAlpha = 0.38f;

float blockExtent(MenuItemKind kind) {
    if (kind == MenuItemKind::Separator) {
        return kSeparatorExtent;
    }
    return kind == MenuItemKind::Heading ? kHeadingExtent : kItemHeight;
}

float leadingSlot(const MenuItemView& view) {
    if (view.iconsPresent) {
        return kIconSlot + kIconGap;
    }
    return view.marksPresent ? kMarkSlot + kMarkGap : 0.0f;
}

float chevronSlot(const MenuItemView& view) {
    return view.submenusPresent ? kChevronWidth + kChevronGap : 0.0f;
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
    void paintMark(PaintContext& context, const MenuItemView& view, const Rect& row,
                   float slot) const;
    void paintIcon(PaintContext& context, const MenuItemView& view, const Rect& row,
                   float slot) const;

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

Size Md3MenuItemVisual::measure(const MenuItemView& view, Size available) {
    (void)available;
    const float height = blockExtent(view.kind);
    if (view.kind == MenuItemKind::Separator) {
        return Size{0.0f, height};
    }
    if (view.kind == MenuItemKind::Heading) {
        // 分组标题不占行首/行尾槽：它只有一行字，与图标/标记的左边对齐。
        const float line =
            2.0f * kItemPaddingX + layout(view, view.label, TypeScale::LabelMedium, 0.0f,
                                          ColorRole::OnSurfaceVariant)
                                       .width();
        return Size{line, height};
    }
    const float leading = 2.0f * kItemPaddingX + leadingSlot(view);
    float line = leading + layout(view, view.label, TypeScale::BodyLarge, 0.0f).width();
    if (!view.shortcut.empty()) {
        line += kShortcutGap +
                layout(view, view.shortcut, TypeScale::BodySmall, 0.0f).width();
    }
    return Size{line + chevronSlot(view), height};
}

void Md3MenuItemVisual::paint(PaintContext& context, const MenuItemView& view) {
    const Rect row = view.bounds;
    if (!(row.width > 0.0f) || !(row.height > 0.0f)) {
        return;
    }
    if (view.kind == MenuItemKind::Separator) {
        // 分隔线贯穿整个容器（MD3 的菜单就是这样），不像行那样缩进。
        const Rect line{row.x, row.y + (row.height - kSeparatorThickness) * 0.5f, row.width,
                        kSeparatorThickness};
        context.drawShape(
            rectShape(line, host_.resolveVisualCorners(CornerRadii{}),
                      host_.resolveVisualSmoothing(CornerSmoothing{})),
            host_.resolveVisualBackground(view.theme.brush(ColorRole::OutlineVariant)));
        return;
    }
    if (view.kind == MenuItemKind::Heading) {
        // 分组标题：只有一行 label-medium 的字，与图标/标记的左边缘对齐，不占行首/行尾
        // 槽、不吃高亮（它压根高亮不了）。
        const float width = (std::max)(row.width - 2.0f * kItemPaddingX, 1.0f);
        const TextLayout title =
            layout(view, view.label, TypeScale::LabelMedium, width, ColorRole::OnSurfaceVariant);
        context.drawText(
            title, Point{row.x + kItemPaddingX, row.y + (row.height - title.height()) * 0.5f},
            view.theme.brush(ColorRole::OnSurfaceVariant));
        return;
    }
    const float radius = view.theme.cornerRadius(ShapeScale::ExtraSmall);
    // 高亮行先铺状态层再画文字：反过来的话文字会被蒙版压暗。
    if ((view.active || view.focused) && view.enabled) {
        const Shape rowShape =
            rectShape(row, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                      host_.resolveVisualSmoothing(CornerSmoothing{}));
        const Color overlay = view.theme.color(ColorRole::OnSurface).withAlpha(kHighlightAlpha);
        context.drawShape(rowShape, host_.resolveVisualBackground(SolidBrush{overlay}));
    }
    const float leading = leadingSlot(view);
    if (leading > 0.0f) {
        // 同一条行首槽只画一样：标记（状态）优先于图标（装饰）。
        const float glyphSlot = view.iconsPresent ? kIconSlot : kMarkSlot;
        if (view.mark != MenuMark::None) {
            paintMark(context, view, row, glyphSlot);
        } else {
            paintIcon(context, view, row, glyphSlot);
        }
    }
    const float trailing = chevronSlot(view);
    const float width =
        (std::max)(row.width - (2.0f * kItemPaddingX + leading) - trailing, 1.0f);
    const float textInset = kItemPaddingX + leading;
    const TextLayout label = layout(view, view.label, TypeScale::BodyLarge, width);
    context.drawText(label,
                     Point{row.x + textInset, row.y + (row.height - label.height()) * 0.5f},
                     textBrush(view, ColorRole::OnSurface));
    if (!view.shortcut.empty()) {
        // 快捷键按自然宽度排：排版把给定宽度当布局宽度回报，传行宽会让它以为自己是一整行
        // 宽，右对齐就跑到行首去了。
        const TextLayout shortcut =
            layout(view, view.shortcut, TypeScale::BodySmall, 0.0f);
        context.drawText(
            shortcut,
            Point{row.x + row.width - kItemPaddingX - trailing - shortcut.width(),
                  row.y + (row.height - shortcut.height()) * 0.5f},
            textBrush(view, ColorRole::OnSurfaceVariant));
    }
    if (view.submenu) {
        // 行尾的箭头：与对勾一样是描边路径，字符会随字体变形而形状属于设计语言。
        StrokeStyle stroke;
        stroke.width = kChevronStroke;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = textBrush(view, ColorRole::OnSurfaceVariant);
        const Point tip{row.x + row.width - kItemPaddingX - kChevronWidth,
                        row.y + (row.height - kChevronHeight) * 0.5f};
        context.drawShape(chevronShape(tip), Brush::none(), stroke);
    }
}

void Md3MenuItemVisual::paintMark(PaintContext& context, const MenuItemView& view,
                                  const Rect& row, float slot) const {
    const float centre = row.y + row.height * 0.5f;
    const float slotX = row.x + kItemPaddingX;
    const Brush brush = textBrush(view, ColorRole::OnSurface);
    if (view.mark == MenuMark::Check) {
        // 对勾是路径（与芯片、复选框同一份 `checkMarkPath`），不是字符：字形会随字体
        // 变形，而这条线的形状属于设计语言。
        StrokeStyle stroke;
        stroke.width = kCheckStroke;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = brush;
        const float top = centre - kCheckSize * 0.5f;
        context.drawShape(
            checkMarkPath(Point{slotX + (slot - kCheckSize) * 0.5f, top}, kCheckSize),
            Brush::none(), stroke);
        return;
    }
    // 单选点：两段半圆弧拼成的整圆，实心填充，画在标记槽里居中。
    const Point centrePoint{slotX + slot * 0.5f, centre};
    context.drawShape(circleShape(centrePoint, kRadioDot * 0.5f), brush);
}

void Md3MenuItemVisual::paintIcon(PaintContext& context, const MenuItemView& view,
                                  const Rect& row, float slot) const {
    if (view.icon.isEmpty()) {
        return;
    }
    // `currentColor` 跟着行的文字色走；禁用态由下面的整体不透明度压下去，这里不再改
    // 颜色（两处都压一次会淡到看不清）。
    const Color tint = view.theme.color(ColorRole::OnSurfaceVariant);
    const float box = (std::min)(kIconSize, slot);
    const Rect target{row.x + kItemPaddingX + (slot - box) * 0.5f,
                      row.y + (row.height - box) * 0.5f, box, box};
    const Transform2D transform =
        view.icon.placement(Size{box, box}, SvgAspectRatio{SvgAlign::MidMid, false})
            .then(Transform2D::translation(Point{target.x, target.y}));
    for (const SvgShape& shape : view.icon.toShapes(SvgPalette{.currentColor = tint})) {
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

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<MenuItemVisual> createMenuItemVisual(VisualHost& host) {
    return std::make_unique<md3::Md3MenuItemVisual>(host);
}

} // namespace jewel::style
