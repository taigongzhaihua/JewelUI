#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

#include "interaction_feedback.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 树条目：标题行单行 56 DIP、带辅助文本 72 DIP；左右各 16 DIP，层级缩进 24 DIP。
// 每一级先留 24 DIP 箭头槽（叶子也留，保证同级标题对齐），再按需放 24 DIP 图标与标题。
constexpr float kOneLineHeight = 56.0f;
constexpr float kTwoLineHeight = 72.0f;
constexpr float kHorizontalInset = 16.0f;
constexpr float kDepthIndent = 24.0f;
constexpr float kChevronSize = 24.0f;
constexpr float kChevronGap = 8.0f;
constexpr float kIconSize = 24.0f;
constexpr float kIconGap = 12.0f;
constexpr float kTrailingGap = 16.0f;
constexpr float kPillInset = 12.0f;
constexpr float kMinWidth = 96.0f;
constexpr float kVerticalInset = 8.0f;
constexpr float kChevronHalfWidth = 6.0f;
constexpr float kChevronHalfHeight = 3.0f;
constexpr float kChevronStroke = 2.0f;
constexpr float kDisabledContentAlpha = 0.38f;
constexpr float kPi = 3.14159265358979323846f;

constexpr TypeScale kTitleScale = TypeScale::BodyLarge;
constexpr TypeScale kSupportingScale = TypeScale::BodyMedium;
constexpr TypeScale kTrailingScale = TypeScale::BodySmall;

Point rotated(Point point, Point centre, float radians) noexcept {
    const float dx = point.x - centre.x;
    const float dy = point.y - centre.y;
    const float cosine = std::cos(radians);
    const float sine = std::sin(radians);
    return Point{centre.x + dx * cosine - dy * sine, centre.y + dx * sine + dy * cosine};
}

// 箭头折线：基准形状朝下，`radians` 为 0 时是向下的 V 形；-π/2 时朝右。
PathShape chevronPath(Point centre, float radians) {
    const Point left =
        rotated(Point{centre.x - kChevronHalfWidth, centre.y - kChevronHalfHeight}, centre,
                radians);
    const Point tip = rotated(Point{centre.x, centre.y + kChevronHalfHeight}, centre, radians);
    const Point right =
        rotated(Point{centre.x + kChevronHalfWidth, centre.y - kChevronHalfHeight}, centre,
                radians);
    PathFigure figure;
    figure.startPoint = left;
    figure.segments = {LineSegment{.point = tip}, LineSegment{.point = right}};
    PathShape shape;
    shape.figures = {figure};
    return shape;
}

class Md3TreeViewItemVisual final : public TreeViewItemVisual {
public:
    explicit Md3TreeViewItemVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const TreeViewItemView& view, Size available) override;
    Shape surface(const TreeViewItemView& view) const override;
    Rect chevronBounds(const TreeViewItemView& view) const override;
    void stateChanged(const TreeViewItemView& view) override;
    void pressed(const TreeViewItemView& view, Point position) override;
    void released(const TreeViewItemView& view) override;
    void paint(PaintContext& context, const TreeViewItemView& view) override;

private:
    float contentLeft(const TreeViewItemView& view) const noexcept;
    Rect pillRect(const TreeViewItemView& view) const noexcept;
    float textStart(const TreeViewItemView& view) const noexcept;
    TextLayout textLayout(const TreeViewItemView& view,
                          std::string_view text,
                          TypeScale scale,
                          const Brush& brush,
                          float width) const;
    float trailingWidth(const TreeViewItemView& view) const;
    Brush resolvedText(const TreeViewItemView& view, ColorRole role) const;
    Color contentColor(const TreeViewItemView& view) const noexcept;
    Color stateLayerColor(const TreeViewItemView& view) const noexcept;
    void paintSvgIcon(PaintContext& context, const TreeViewItemView& view,
                      const Rect& slot) const;

    VisualHost& host_;
    InteractionFeedback feedback_;
};

float Md3TreeViewItemVisual::contentLeft(const TreeViewItemView& view) const noexcept {
    const int depth = (std::max)(view.depth, 0);
    return view.bounds.x + kHorizontalInset + static_cast<float>(depth) * kDepthIndent;
}

Rect Md3TreeViewItemVisual::pillRect(const TreeViewItemView& view) const noexcept {
    const Rect& bounds = view.bounds;
    const float inset = (std::min)(kPillInset, (std::max)(bounds.width * 0.5f, 0.0f));
    return Rect{bounds.x + inset, bounds.y,
                (std::max)(bounds.width - 2.0f * inset, 0.0f), bounds.height};
}

float Md3TreeViewItemVisual::textStart(const TreeViewItemView& view) const noexcept {
    float x = contentLeft(view) + kChevronSize + kChevronGap;
    if (!view.icon.isEmpty()) {
        x += kIconSize + kIconGap;
    }
    return x;
}

TextLayout Md3TreeViewItemVisual::textLayout(const TreeViewItemView& view,
                                             std::string_view text,
                                             TypeScale scale,
                                             const Brush& brush,
                                             float width) const {
    const TypeStyle& type = view.theme.typography(scale);
    TextStyle style;
    style.font = host_.resolveVisualFont(type.font);
    style.lineHeight = type.lineHeight;
    style.letterSpacing = type.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.maxLines = 1;
    style.trimming = TextTrimming::CharacterEllipsis;
    style.foreground = brush;
    return TextLayout::create(text, style, width, view.dpiScale);
}

float Md3TreeViewItemVisual::trailingWidth(const TreeViewItemView& view) const {
    if (view.trailingText.empty()) {
        return 0.0f;
    }
    return textLayout(view, view.trailingText, kTrailingScale,
                      resolvedText(view, ColorRole::OnSurfaceVariant), 0.0f)
        .width();
}

Brush Md3TreeViewItemVisual::resolvedText(const TreeViewItemView& view, ColorRole role) const {
    if (!view.enabled) {
        return SolidBrush{view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha)};
    }
    const ColorRole actual = view.selected ? ColorRole::OnSecondaryContainer : role;
    return host_.resolveVisualForeground(view.theme.brush(actual));
}

Color Md3TreeViewItemVisual::contentColor(const TreeViewItemView& view) const noexcept {
    if (!view.enabled) {
        return view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha);
    }
    return view.theme.color(view.selected ? ColorRole::OnSecondaryContainer
                                         : ColorRole::OnSurfaceVariant);
}

Color Md3TreeViewItemVisual::stateLayerColor(const TreeViewItemView& view) const noexcept {
    return view.theme.color(view.selected ? ColorRole::OnSecondaryContainer
                                         : ColorRole::OnSurface);
}

Rect Md3TreeViewItemVisual::chevronBounds(const TreeViewItemView& view) const {
    if (!view.expandable) {
        return Rect{};
    }
    const float left = contentLeft(view);
    const float x = (std::max)(view.bounds.x, left - 8.0f);
    const float right = (std::min)(view.bounds.right(), left + kChevronSize + 8.0f);
    return Rect{x, view.bounds.y, (std::max)(right - x, 0.0f), view.bounds.height};
}

Shape Md3TreeViewItemVisual::surface(const TreeViewItemView& view) const {
    const Rect pill = pillRect(view);
    if (!(pill.width > 0.0f) || !(pill.height > 0.0f)) {
        return Shape{};
    }
    const float shorter =
        (std::max)(0.0f, (std::min)(pill.width, pill.height));
    const float radius = view.theme.cornerRadius(ShapeScale::Full, shorter);
    return rectShape(pill, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Size Md3TreeViewItemVisual::measure(const TreeViewItemView& view, Size available) {
    const Brush titleBrush = resolvedText(view, ColorRole::OnSurface);
    const Brush supportingBrush = resolvedText(view, ColorRole::OnSurfaceVariant);
    float naturalText = 0.0f;
    float blockHeight = 0.0f;
    if (!view.header.empty()) {
        const TextLayout title = textLayout(view, view.header, kTitleScale, titleBrush, 0.0f);
        naturalText = (std::max)(naturalText, title.width());
        blockHeight += title.height();
    }
    if (!view.supportingText.empty()) {
        const TextLayout supporting =
            textLayout(view, view.supportingText, kSupportingScale, supportingBrush, 0.0f);
        naturalText = (std::max)(naturalText, supporting.width());
        blockHeight += supporting.height();
    }
    const float trailing = trailingWidth(view);
    const float start =
        kHorizontalInset + static_cast<float>((std::max)(view.depth, 0)) * kDepthIndent +
        kChevronSize + kChevronGap +
        (view.icon.isEmpty() ? 0.0f : kIconSize + kIconGap);
    const float end = kHorizontalInset + (trailing > 0.0f ? trailing + kTrailingGap : 0.0f);
    const float natural = (std::max)(kMinWidth, start + naturalText + end);
    const float width = std::isfinite(available.width)
                            ? (std::min)(natural, (std::max)(available.width, 0.0f))
                            : natural;
    float height = view.supportingText.empty() ? kOneLineHeight : kTwoLineHeight;
    height = (std::max)(height, blockHeight + 2.0f * kVerticalInset);
    return Size{(std::max)(width, 0.0f), height};
}

void Md3TreeViewItemVisual::stateChanged(const TreeViewItemView& view) {
    feedback_.stateChanged(view.theme, view.enabled && view.hovered,
                           view.enabled && view.pressed, view.enabled && view.focused);
}

void Md3TreeViewItemVisual::pressed(const TreeViewItemView& view, Point position) {
    (void)view;
    feedback_.pressed(position);
}

void Md3TreeViewItemVisual::released(const TreeViewItemView& view) {
    (void)view;
    feedback_.released();
}

void Md3TreeViewItemVisual::paintSvgIcon(PaintContext& context, const TreeViewItemView& view,
                                         const Rect& slot) const {
    if (view.icon.isEmpty()) {
        return;
    }
    const Color tint = contentColor(view);
    const float box = (std::min)(kIconSize, (std::min)(slot.width, slot.height));
    const Rect target{slot.x + (slot.width - box) * 0.5f,
                      slot.y + (slot.height - box) * 0.5f, box, box};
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
        if (shape.opacity < 1.0f) {
            fill = fill.withOpacity(shape.opacity);
            if (!stroke.isEmpty()) {
                stroke.brush = stroke.brush.withOpacity(shape.opacity);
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

void Md3TreeViewItemVisual::paint(PaintContext& context, const TreeViewItemView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    const Shape container = surface(view);
    if (view.selected && !container.isEmpty()) {
        const Brush fill =
            host_.resolveVisualBackground(theme.brush(ColorRole::SecondaryContainer));
        if (!fill.isNone()) {
            context.drawShape(container, fill);
        }
    }
    if (view.enabled && !container.isEmpty()) {
        const Color tint = stateLayerColor(view);
        feedback_.paintStateLayers(context, container, tint);
        feedback_.paintRipple(context, container, pillRect(view), tint);
    }

    if (view.expandable) {
        const float left = contentLeft(view);
        const Point centre{left + kChevronSize * 0.5f, bounds.y + bounds.height * 0.5f};
        const float reveal = std::clamp(view.reveal, 0.0f, 1.0f);
        const float angle = -kPi * 0.5f * (1.0f - reveal);
        StrokeStyle stroke;
        stroke.width = kChevronStroke;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = SolidBrush{contentColor(view)};
        context.drawShape(chevronPath(centre, angle), Brush::none(), stroke);
    }

    if (!view.icon.isEmpty()) {
        const Rect slot{contentLeft(view) + kChevronSize + kChevronGap,
                        bounds.y + (bounds.height - kIconSize) * 0.5f, kIconSize, kIconSize};
        paintSvgIcon(context, view, slot);
    }

    const float textX = textStart(view);
    const float trailing = trailingWidth(view);
    const float textRight =
        bounds.right() - kHorizontalInset - (trailing > 0.0f ? trailing + kTrailingGap : 0.0f);
    const float textWidth = (std::max)(textRight - textX, 0.0f);
    if (textWidth > 0.0f) {
        const Brush titleBrush = resolvedText(view, ColorRole::OnSurface);
        const TextLayout title = textLayout(view, view.header, kTitleScale, titleBrush, textWidth);
        float blockHeight = view.header.empty() ? 0.0f : title.height();
        std::optional<TextLayout> supporting;
        const Brush supportingBrush = resolvedText(view, ColorRole::OnSurfaceVariant);
        if (!view.supportingText.empty()) {
            supporting = textLayout(view, view.supportingText, kSupportingScale,
                                    supportingBrush, textWidth);
            blockHeight += supporting->height();
        }
        const float blockY = bounds.y + (bounds.height - blockHeight) * 0.5f;
        const Rect textBox{textX, bounds.y, textWidth, bounds.height};
        context.pushClip(rectShape(textBox, CornerRadii{}, CornerSmoothing{}));
        if (!view.header.empty()) {
            context.drawText(title, Point{textX, blockY}, titleBrush);
        }
        if (supporting.has_value()) {
            context.drawText(*supporting,
                             Point{textX, blockY + (view.header.empty() ? 0.0f : title.height())},
                             supportingBrush);
        }
        context.popClip();
    }

    if (!view.trailingText.empty()) {
        const Brush trailingBrush = resolvedText(view, ColorRole::OnSurfaceVariant);
        const TextLayout layout =
            textLayout(view, view.trailingText, kTrailingScale, trailingBrush, 0.0f);
        const Point origin{bounds.right() - kHorizontalInset - layout.width(),
                           bounds.y + (bounds.height - layout.height()) * 0.5f};
        context.drawText(layout, origin, trailingBrush);
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<TreeViewItemVisual> createTreeViewItemVisual(VisualHost& host) {
    return std::make_unique<md3::Md3TreeViewItemVisual>(host);
}

} // namespace jewel::style
