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
#include "popup_shadow.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 菜单（m3.material.io）：`surface-container` 的容器、`corner-extra-small`、行高 48。
// 容器上下各 8 DIP 内边距；**横向留给行自己的内边距**——行因此只从容器边内缩 8 DIP，
// 行内再留 12 DIP 给文字，文字离容器边 20 DIP，高亮块也不会贴着容器的圆角。
constexpr float kItemHeight = 48.0f;
constexpr float kPaddingY = 8.0f;
constexpr float kPaddingX = 8.0f;
constexpr float kItemPaddingX = 12.0f;
// 分隔线：1 DIP 的线，上下各留 8 DIP，因此占 9 DIP 的整块高度。
constexpr float kSeparatorExtent = 9.0f;
constexpr float kSeparatorThickness = 1.0f;
// 分组标题：`label-medium` 的 16 DIP 行高，上下各留 8 DIP，因此占 32 DIP。字色是
// `on-surface-variant`——标题是说明，不是可点的项，所以比行的正文淡一档。
constexpr float kHeadingExtent = 32.0f;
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
// 菜单宽度上下限：MD3 给的是 112..280 DIP。
constexpr float kMinWidth = 112.0f;
constexpr float kMaxWidth = 280.0f;
// 高亮行的状态层强度（MD3 的悬停蒙版）与禁用行的内容透明度（38%）。
constexpr float kHighlightAlpha = 0.08f;
constexpr float kDisabledAlpha = 0.38f;

// 每一行占多高：普通行一档，分隔线与分组标题各自一档。
float blockExtent(const MenuEntry& entry) {
    if (entry.separator) {
        return kSeparatorExtent;
    }
    return entry.heading ? kHeadingExtent : kItemHeight;
}

// 整圆：两段半圆弧，实心填充交给 `drawShape()`。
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

// 菜单里有没有带标记的行：有就统一留出标记槽。分隔线与分组标题不算行。
bool hasMarks(std::span<const MenuEntry> entries) {
    return std::any_of(entries.begin(), entries.end(),
                       [](const MenuEntry& entry) {
                           return !entry.separator && !entry.heading &&
                                  entry.mark != MenuMark::None;
                       });
}

// 菜单里有没有带图标的行：有就把行首槽按图标的宽度来留（标记也一起跟着用）。
bool hasIcons(std::span<const MenuEntry> entries) {
    return std::any_of(entries.begin(), entries.end(),
                       [](const MenuEntry& entry) {
                           return !entry.separator && !entry.heading && !entry.icon.isEmpty();
                       });
}

// 行首槽的宽度（含与文字之间的间隙）：图标优先占这条槽，其次才是标记。
float leadingSlot(std::span<const MenuEntry> entries) {
    if (hasIcons(entries)) {
        return kIconSlot + kIconGap;
    }
    return hasMarks(entries) ? kMarkSlot + kMarkGap : 0.0f;
}

// 菜单里有没有带下一级的行：有就统一在行尾留出箭头槽，快捷键才不会一行一个位置。
bool hasSubmenus(std::span<const MenuEntry> entries) {
    return std::any_of(entries.begin(), entries.end(),
                       [](const MenuEntry& entry) {
                           return !entry.separator && !entry.heading && entry.submenu != nullptr;
                       });
}

// 行尾的箭头槽宽度（含与快捷键之间的间隙）。
float chevronSlot(std::span<const MenuEntry> entries) {
    return hasSubmenus(entries) ? kChevronWidth + kChevronGap : 0.0f;
}

// 朝右的小箭头：两段直线拼成的折线，与对勾同样描边而不是画字符。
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

// 行的内容区（容器左右内边距之后的那一块）。行下标即数据下标，分隔线也算一行；
// `offset` 是内容的滚动量，行因此会整体上移。
Rect rowRect(const Rect& card, std::span<const MenuEntry> entries, std::size_t index,
             float offset) {
    float top = card.y + kPaddingY - offset;
    for (std::size_t cursor = 0; cursor < index && cursor < entries.size(); ++cursor) {
        top += blockExtent(entries[cursor]);
    }
    return Rect{card.x + kPaddingX, top, (std::max)(card.width - 2.0f * kPaddingX, 0.0f),
                index < entries.size() ? blockExtent(entries[index]) : 0.0f};
}

// 菜单的 MD3 外观：一块比页面高一层的容器，每行文字左对齐、快捷键右对齐。
//
// 没有状态组、没有动画：菜单一出现就该是最终样子，高亮行的切换是即时的（系统的下拉菜单
// 也是这个观感）。逐行过渡留给以后真正需要它的控件。
class Md3MenuVisual final : public MenuVisual {
public:
    explicit Md3MenuVisual(VisualHost& host) : host_(host) {}

    float shadowBleed() const override { return popupShadowBleed(); }
    Size measure(const MenuView& view, Size available) override;
    float contentHeight(const MenuView& view) override;
    Rect entryBounds(const MenuView& view, std::size_t index) override;
    std::size_t entryAt(const MenuView& view, Point point) const override;
    Rect submenuAnchor(const MenuView& view, std::size_t index) override;
    void paint(PaintContext& context, const MenuView& view) override;

private:
    Rect cardBounds(const MenuView& view) const;
    TextLayout layout(const MenuView& view, std::string_view text, TypeScale scale, float width,
                      const MenuEntry& entry, ColorRole role = ColorRole::OnSurface) const;
    // 一行文字的可用宽度（扣掉标记槽）。
    float textWidth(const MenuView& view, const Rect& row) const;
    // 文字颜色：禁用时整行变淡。
    Brush textBrush(const MenuView& view, ColorRole role, const MenuEntry& entry) const;
    // 行首标记：对勾是字形，单选点是圆（全圆角的矩形）。
    void paintMark(PaintContext& context, const MenuView& view, const MenuEntry& entry,
                   const Rect& row, float slot) const;
    // 行首图标：把 `entry.icon` 等比摆进槽里，`currentColor` 用行的文字色解析。
    void paintIcon(PaintContext& context, const MenuView& view, const MenuEntry& entry,
                   const Rect& row, float slot) const;

    VisualHost& host_;
};

Rect Md3MenuVisual::cardBounds(const MenuView& view) const {
    const float bleed = popupShadowBleed();
    return Rect{view.bounds.x + bleed,
                view.bounds.y + bleed,
                (std::max)(view.bounds.width - 2.0f * bleed, 0.0f),
                (std::max)(view.bounds.height - 2.0f * bleed, 0.0f)};
}

float Md3MenuVisual::textWidth(const MenuView& view, const Rect& row) const {
    const float leading = 2.0f * kItemPaddingX + leadingSlot(view.entries);
    const float trailing = chevronSlot(view.entries);
    return (std::max)(row.width - leading - trailing, 1.0f);
}

Brush Md3MenuVisual::textBrush(const MenuView& view, ColorRole role,
                               const MenuEntry& entry) const {
    if (entry.enabled) {
        return view.theme.brush(role);
    }
    const Color color = view.theme.color(role);
    return SolidBrush{color.withAlpha(kDisabledAlpha)};
}

TextLayout Md3MenuVisual::layout(const MenuView& view, std::string_view text, TypeScale scale,
                                 float width, const MenuEntry& entry, ColorRole role) const {
    const style::TypeStyle& type = view.theme.typography(scale);
    TextStyle style;
    style.font = host_.resolveVisualFont(type.font);
    style.lineHeight = type.lineHeight;
    style.letterSpacing = type.letterSpacing;
    // 菜单不折行：每一行都是一句话，一行宽了就靠菜单整体的宽度上限说话。
    style.wrapping = TextWrapping::NoWrap;
    style.foreground = textBrush(view, role, entry);
    return TextLayout::create(text, style, width, view.dpiScale);
}

float Md3MenuVisual::contentHeight(const MenuView& view) {
    float height = 2.0f * kPaddingY;
    for (const MenuEntry& entry : view.entries) {
        height += blockExtent(entry);
    }
    return height;
}

Rect Md3MenuVisual::entryBounds(const MenuView& view, std::size_t index) {
    if (index >= view.entries.size()) {
        return {};
    }
    return rowRect(cardBounds(view), view.entries, index, view.scrollOffset);
}

Rect Md3MenuVisual::submenuAnchor(const MenuView& view, std::size_t index) {
    const Rect row = entryBounds(view, index);
    if (!(row.height > 0.0f)) {
        return row;
    }
    // 下一级贴着**卡片**的右边，而不是贴着行：行比卡片内缩了一圈内边距，照行摆会让
    // 子菜单压进卡片里，看起来像浮层叠错了位置。
    const Rect card = cardBounds(view);
    return Rect{card.x + card.width, row.y, 0.0f, row.height};
}

Size Md3MenuVisual::measure(const MenuView& view, Size available) {
    // 宽度：量每一行的文字与快捷键，取最宽的一条（再加上行自己的左右内边距），再夹到
    // MD3 的 112..280。菜单不折行，因此排版时给的是"不限制"的宽度，量出来的就是这一行
    // 真正有多宽。
    const float leading =
        2.0f * kItemPaddingX + leadingSlot(view.entries);
    const float trailing = chevronSlot(view.entries);
    float widest = 0.0f;
    for (const MenuEntry& entry : view.entries) {
        if (entry.separator) {
            continue;
        }
        if (entry.heading) {
            // 分组标题不占行首/行尾槽：它只有一行字，与图标/标记的左边对齐。
            const float line =
                2.0f * kItemPaddingX +
                layout(view, entry.label, TypeScale::LabelMedium, 0.0f, entry,
                       ColorRole::OnSurfaceVariant)
                    .width();
            widest = (std::max)(widest, line);
            continue;
        }
        float line = leading + layout(view, entry.label, TypeScale::BodyLarge, 0.0f, entry).width();
        if (!entry.shortcut.empty()) {
            line += kShortcutGap +
                    layout(view, entry.shortcut, TypeScale::BodySmall, 0.0f, entry).width();
        }
        widest = (std::max)(widest, line);
    }
    float cardWidth = (std::clamp)(widest + trailing + 2.0f * kPaddingX, kMinWidth, kMaxWidth);
    const float bleed = popupShadowBleed();
    if (std::isfinite(available.width)) {
        // 可用宽度更窄时（贴着屏幕边缘）继续收窄，否则浮层会跑出工作区。
        cardWidth = (std::min)(cardWidth, (std::max)(available.width - 2.0f * bleed, 1.0f));
    }
    // 高度：内容比可用高度还高时不硬撑——窗口会被工作区夹住，硬撑只会把行画到容器外面。
    // 收窄之后由控件的滚动偏移把看不见的行推出来。
    float cardHeight = contentHeight(view);
    if (std::isfinite(available.height)) {
        cardHeight = (std::min)(cardHeight, (std::max)(available.height - 2.0f * bleed, 1.0f));
    }
    return Size{cardWidth + 2.0f * bleed, cardHeight + 2.0f * bleed};
}

std::size_t Md3MenuVisual::entryAt(const MenuView& view, Point point) const {
    const Rect card = cardBounds(view);
    if (!card.contains(point)) {
        return MenuView::kNoEntry;
    }
    // 行是"内容坐标 + 滚动偏移"，因此从容器顶一路累加并扣掉偏移，与绘制用的是同一段
    // 计算（`rowRect`）。
    float top = card.y + kPaddingY - view.scrollOffset;
    for (std::size_t index = 0; index < view.entries.size(); ++index) {
        const float extent = blockExtent(view.entries[index]);
        if (point.y >= top && point.y < top + extent) {
            // 分隔线与分组标题都不是可点的行。
            const MenuEntry& entry = view.entries[index];
            return (entry.separator || entry.heading) ? MenuView::kNoEntry : index;
        }
        top += extent;
    }
    return MenuView::kNoEntry;
}

void Md3MenuVisual::paint(PaintContext& context, const MenuView& view) {
    const Rect card = cardBounds(view);
    if (!(card.width > 0.0f) || !(card.height > 0.0f)) {
        return;
    }
    const float radius = view.theme.cornerRadius(ShapeScale::ExtraSmall);
    const Shape surface =
        rectShape(card, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                  host_.resolveVisualSmoothing(CornerSmoothing{}));
    // 阴影压在容器下面，否则会把容器自己涂暗。浮层用包里那套两层的柔和阴影，
    // 不用高度档位（档位的模糊半径是移动端尺码，在 PC 上又小又硬）。
    paintPopupShadow(context, host_, view.theme, surface);
    context.drawShape(surface,
                      host_.resolveVisualBackground(view.theme.brush(ColorRole::SurfaceContainer)));

    // 行画在容器轮廓里：菜单比可用高度高时，滚出去的行必须被剪掉，不能画到容器外面。
    context.pushClip(card);
    for (std::size_t index = 0; index < view.entries.size(); ++index) {
        const MenuEntry& entry = view.entries[index];
        const Rect row = rowRect(card, view.entries, index, view.scrollOffset);
        // 整行都在容器外：连指令都不必记。
        if (row.y + row.height <= card.y || row.y >= card.y + card.height) {
            continue;
        }
        if (entry.separator) {
            // 分隔线贯穿整个容器（MD3 的菜单就是这样），不像行那样缩进。
            const Rect line{card.x, row.y + (kSeparatorExtent - kSeparatorThickness) * 0.5f,
                            card.width, kSeparatorThickness};
            context.drawShape(
                rectShape(line, host_.resolveVisualCorners(CornerRadii{}),
                          host_.resolveVisualSmoothing(CornerSmoothing{})),
                host_.resolveVisualBackground(view.theme.brush(ColorRole::OutlineVariant)));
            continue;
        }
        if (entry.heading) {
            // 分组标题：只有一行 `label-medium` 的字，与图标/标记的左边缘对齐，不占行首/
            // 行尾槽、不吃高亮（它压根高亮不了）。字色用 `on-surface-variant`：标题是说明，
            // 比可点的正文淡一档。
            const float width = (std::max)(row.width - 2.0f * kItemPaddingX, 1.0f);
            const TextLayout title =
                layout(view, entry.label, TypeScale::LabelMedium, width, entry,
                       ColorRole::OnSurfaceVariant);
            context.drawText(
                title,
                Point{row.x + kItemPaddingX, row.y + (row.height - title.height()) * 0.5f},
                view.theme.brush(ColorRole::OnSurfaceVariant));
            continue;
        }
        // 高亮行先铺状态层再画文字：反过来的话文字会被蒙版压暗。
        if (index == view.highlighted && entry.enabled) {
            const Shape rowShape =
                rectShape(row, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                          host_.resolveVisualSmoothing(CornerSmoothing{}));
            const Color overlay = view.theme.color(ColorRole::OnSurface).withAlpha(kHighlightAlpha);
            context.drawShape(rowShape, host_.resolveVisualBackground(SolidBrush{overlay}));
        }
        const float width = textWidth(view, row);
        const float leading = leadingSlot(view.entries);
        if (leading > 0.0f) {
            // 同一条行首槽只画一样：标记（状态）优先于图标（装饰）。
            const float glyphSlot = hasIcons(view.entries) ? kIconSlot : kMarkSlot;
            if (entry.mark != MenuMark::None) {
                paintMark(context, view, entry, row, glyphSlot);
            } else {
                paintIcon(context, view, entry, row, glyphSlot);
            }
        }
        const float textInset = kItemPaddingX + leading;
        const TextLayout label = layout(view, entry.label, TypeScale::BodyLarge, width, entry);
        context.drawText(label,
                         Point{row.x + textInset, row.y + (row.height - label.height()) * 0.5f},
                         textBrush(view, ColorRole::OnSurface, entry));
        if (!entry.shortcut.empty()) {
            // 快捷键按自然宽度排：排版把给定宽度当布局宽度回报，传行宽会让它以为自己是
            // 一整行宽，右对齐就跑到行首去了。
            const TextLayout shortcut =
                layout(view, entry.shortcut, TypeScale::BodySmall, 0.0f, entry);
            context.drawText(
                shortcut,
                Point{row.x + row.width - kItemPaddingX - chevronSlot(view.entries) -
                          shortcut.width(),
                      row.y + (row.height - shortcut.height()) * 0.5f},
                textBrush(view, ColorRole::OnSurfaceVariant, entry));
        }
        if (entry.submenu != nullptr) {
            // 行尾的箭头：与对勾一样是描边路径，字符会随字体变形而形状属于设计语言。
            StrokeStyle stroke;
            stroke.width = kChevronStroke;
            stroke.cap = LineCap::Round;
            stroke.join = LineJoin::Round;
            stroke.brush = textBrush(view, ColorRole::OnSurfaceVariant, entry);
            const Point tip{row.x + row.width - kItemPaddingX - kChevronWidth,
                            row.y + (row.height - kChevronHeight) * 0.5f};
            context.drawShape(chevronShape(tip), Brush::none(), stroke);
        }
    }
    context.popClip();
}

void Md3MenuVisual::paintMark(PaintContext& context, const MenuView& view,
                              const MenuEntry& entry, const Rect& row, float slot) const {
    const float centre = row.y + row.height * 0.5f;
    const float slotX = row.x + kItemPaddingX;
    const Brush brush = textBrush(view, ColorRole::OnSurface, entry);
    if (entry.mark == MenuMark::Check) {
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

void Md3MenuVisual::paintIcon(PaintContext& context, const MenuView& view,
                              const MenuEntry& entry, const Rect& row, float slot) const {
    if (entry.icon.isEmpty()) {
        return;
    }
    // `currentColor` 跟着行的文字色走；禁用态由下面的整体不透明度压下去，这里不再改颜色
    // （两处都压一次会淡到看不清）。
    const Color tint = view.theme.color(ColorRole::OnSurfaceVariant);
    const float box = (std::min)(kIconSize, slot);
    const Rect target{row.x + kItemPaddingX + (slot - box) * 0.5f,
                      row.y + (row.height - box) * 0.5f, box, box};
    const Transform2D transform =
        entry.icon.placement(Size{box, box}, SvgAspectRatio{SvgAlign::MidMid, false})
            .then(Transform2D::translation(Point{target.x, target.y}));
    // 每行一次 `toShapes()`：菜单的绘制列表是缓存的，只有高亮/滚动这类改动才会重画。
    for (const SvgShape& shape : entry.icon.toShapes(SvgPalette{.currentColor = tint})) {
        const Shape geometry = shape.shape.transformed(transform);
        if (geometry.isEmpty()) {
            continue;
        }
        Brush fill = shape.fill;
        StrokeStyle stroke = shape.stroke;
        // 禁用态按整体不透明度压下去，而不是改颜色：多色图标也一起变淡。
        const float opacity = shape.opacity * (entry.enabled ? 1.0f : kDisabledAlpha);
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

} // namespace
} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<MenuVisual> createMenuVisual(VisualHost& host) {
    return std::make_unique<md3::Md3MenuVisual>(host);
}

} // namespace jewel::style
