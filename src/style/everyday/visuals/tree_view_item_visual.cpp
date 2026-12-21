#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/svg_document.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <optional>
#include <string_view>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 树视图条目（设计 10 §6.1）：行最小 32、每级缩进 16、展开箭头 14、箭头与
// 标题距 6；行状态同 ListItem；箭头旋转 90°、120ms；选中用 PrimaryContainer。
constexpr float kMinHeight = 32.0f;
constexpr float kHorizontalInset = 10.0f;
constexpr float kDepthIndent = 16.0f;
constexpr float kChevronSize = 14.0f;
constexpr float kChevronGap = 6.0f;
constexpr float kIconSize = 16.0f;
constexpr float kIconGap = 6.0f;
constexpr float kCornerRadius = 6.0f;
constexpr float kCheckSize = 14.0f;
constexpr std::int64_t kSelectMs = 120;

class EverydayTreeViewItemVisual final : public TreeViewItemVisual {
public:
    explicit EverydayTreeViewItemVisual(VisualHost& host)
        : host_(host), feedback_(host), selected_(host.createAnimatedValue(0.0f)) {}

    Size measure(const TreeViewItemView& view, Size available) override;
    Shape surface(const TreeViewItemView& view) const override;
    Rect chevronBounds(const TreeViewItemView& view) const override;
    void stateChanged(const TreeViewItemView& view) override;
    void pressed(const TreeViewItemView& view, Point position) override;
    void released(const TreeViewItemView& view) override;
    void paint(PaintContext& context, const TreeViewItemView& view) override;

private:
    float contentLeft(const TreeViewItemView& view) const noexcept;
    Color foreground(const TreeViewItemView& view, bool strong) const;
    TextLayout textLayout(const TreeViewItemView& view,
                          std::string_view text,
                          TypeScale scale,
                          const Brush& brush,
                          float width) const;
    void paintIcon(PaintContext& context, const TreeViewItemView& view, const Rect& box) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
    anim::AnimatedValue<float> selected_;
    bool selectedState_ = false;
};

float EverydayTreeViewItemVisual::contentLeft(const TreeViewItemView& view) const noexcept {
    const int depth = (std::max)(view.depth, 0);
    return view.bounds.x + kHorizontalInset + static_cast<float>(depth) * kDepthIndent;
}

Color EverydayTreeViewItemVisual::foreground(const TreeViewItemView& view, bool strong) const {
    if (!view.enabled) {
        return detail::disabledText(view.theme);
    }
    if (view.selected) {
        return view.theme.color(ColorRole::OnPrimaryContainer);
    }
    return view.theme.color(strong ? ColorRole::OnSurface : ColorRole::OnSurfaceVariant);
}

TextLayout EverydayTreeViewItemVisual::textLayout(const TreeViewItemView& view,
                                                  std::string_view text,
                                                  TypeScale scale,
                                                  const Brush& brush,
                                                  float width) const {
    TextStyle style = detail::textStyle(host_, view.theme, scale, brush);
    style.wrapping = TextWrapping::NoWrap;
    return TextLayout::create(text, style, width, view.dpiScale);
}

void EverydayTreeViewItemVisual::paintIcon(PaintContext& context,
                                           const TreeViewItemView& view,
                                           const Rect& box) const {
    if (view.icon.isEmpty()) {
        return;
    }
    const float actual = (std::min)(kIconSize, (std::min)(box.width, box.height));
    if (!(actual > 0.0f)) {
        return;
    }
    const Rect target{box.x + (box.width - actual) * 0.5f, box.y + (box.height - actual) * 0.5f,
                      actual, actual};
    const Transform2D transform =
        view.icon.placement(Size{actual, actual}, SvgAspectRatio{SvgAlign::MidMid, false})
            .then(Transform2D::translation(Point{target.x, target.y}));
    const Color tint = foreground(view, false);
    for (const SvgShape& shape : view.icon.toShapes(SvgPalette{.currentColor = tint})) {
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

Shape EverydayTreeViewItemVisual::surface(const TreeViewItemView& view) const {
    return detail::roundedRect(host_, view.theme, view.bounds, kCornerRadius);
}

Rect EverydayTreeViewItemVisual::chevronBounds(const TreeViewItemView& view) const {
    if (!view.expandable) {
        return Rect{};
    }
    return Rect{contentLeft(view), view.bounds.y + (view.bounds.height - kChevronSize) * 0.5f,
                kChevronSize, kChevronSize};
}

Size EverydayTreeViewItemVisual::measure(const TreeViewItemView& view, Size available) {
    float x = kHorizontalInset + kChevronSize + kChevronGap;
    if (!view.icon.isEmpty()) {
        x += kIconSize + kIconGap;
    }
    const TextLayout headline =
        textLayout(view, view.header, TypeScale::BodyMedium,
                   SolidBrush{foreground(view, true)}, 0.0f);
    float width = x + headline.width() + kHorizontalInset;
    float height = (std::max)(kMinHeight, headline.height() + 8.0f);
    if (!view.supportingText.empty()) {
        const TextLayout supporting =
            textLayout(view, view.supportingText, TypeScale::BodySmall,
                       SolidBrush{foreground(view, false)}, 0.0f);
        width = (std::max)(width, x + supporting.width() + kHorizontalInset);
        height = (std::max)(height, headline.height() + supporting.height() + 8.0f);
    }
    if (!view.trailingText.empty()) {
        const TextLayout trailing =
            textLayout(view, view.trailingText, TypeScale::LabelMedium,
                       SolidBrush{foreground(view, false)}, 0.0f);
        width += kIconGap + trailing.width();
    }
    if (std::isfinite(available.width)) {
        width = (std::min)(width, (std::max)(available.width, 0.0f));
    }
    return Size{width, height};
}

void EverydayTreeViewItemVisual::stateChanged(const TreeViewItemView& view) {
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
    if (view.selected != selectedState_) {
        selectedState_ = view.selected;
        host_.animateVisual(anim::tween(selected_, view.selected ? 1.0f : 0.0f,
                                        detail::scaledDuration(view.theme, kSelectMs),
                                        detail::kEaseInOut));
    }
}

void EverydayTreeViewItemVisual::pressed(const TreeViewItemView& view, Point position) {
    feedback_.pressed(view.theme, position);
}

void EverydayTreeViewItemVisual::released(const TreeViewItemView& view) {
    feedback_.released(view.theme);
}

void EverydayTreeViewItemVisual::paint(PaintContext& context, const TreeViewItemView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    if (view.selected != selectedState_) {
        // 树条目常以分离方式创建后直接交给 TreeView；绘制时补齐当前选中态。
        selectedState_ = view.selected;
        selected_.set(view.selected ? 1.0f : 0.0f);
    }
    const Shape shape = surface(view);
    const float selected = std::clamp(selected_.get(), 0.0f, 1.0f);
    if (selected > 0.0f && view.enabled) {
        context.drawShape(shape,
                          SolidBrush{theme.color(ColorRole::PrimaryContainer).withAlpha(selected)});
    }
    const detail::FeedbackColors colors =
        view.selected ? detail::selectedFeedback(theme) : detail::neutralFeedback(theme);
    if (view.enabled) {
        feedback_.paintStateLayers(context, theme, shape, colors);
    }

    float x = contentLeft(view);
    if (view.expandable) {
        const Rect chevronBox = chevronBounds(view);
        // 箭头从向右（收起）顺时针旋转到向下（展开）90°。
        const float progress = std::clamp(view.reveal, 0.0f, 1.0f);
        const float angle = -1.5707963267948966f * (1.0f - progress);
        const float cx = chevronBox.x + chevronBox.width * 0.5f;
        const float cy = chevronBox.y + chevronBox.height * 0.5f;
        const float half = kChevronSize * 0.5f;
        const auto rotate = [cx, cy, angle](float dx, float dy) {
            const float c = std::cos(angle);
            const float s = std::sin(angle);
            return Point{cx + dx * c - dy * s, cy + dx * s + dy * c};
        };
        const PathShape chevron{.figures = {PathFigure{
                                     .startPoint = rotate(-half * 0.5f, -half * 0.25f),
                                     .segments = {LineSegment{rotate(0.0f, half * 0.4f)},
                                                  LineSegment{rotate(half * 0.5f, -half * 0.25f)}},
                                     .isClosed = false,
                                 }}};
        StrokeStyle stroke;
        stroke.width = 1.5f;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = SolidBrush{foreground(view, false)};
        context.drawShape(chevron, Brush::none(), stroke);
        x += kChevronSize + kChevronGap;
    } else {
        x += kChevronSize + kChevronGap;
    }
    if (!view.icon.isEmpty()) {
        const Rect iconBox{x, bounds.y + (bounds.height - kIconSize) * 0.5f, kIconSize,
                           kIconSize};
        paintIcon(context, view, iconBox);
        x += kIconSize + kIconGap;
    }
    float trailingWidth = 0.0f;
    if (!view.trailingText.empty()) {
        trailingWidth =
            textLayout(view, view.trailingText, TypeScale::LabelMedium,
                       SolidBrush{foreground(view, false)}, 0.0f)
                .width();
    }
    const float right = bounds.right() - kHorizontalInset -
                        (view.selected ? kCheckSize + kIconGap : 0.0f) -
                        (trailingWidth > 0.0f ? trailingWidth + kIconGap : 0.0f);
    const float textWidth = (std::max)(right - x, 0.0f);
    if (textWidth > 0.0f && !view.header.empty()) {
        const Brush strong = SolidBrush{foreground(view, true)};
        const TextLayout headline =
            textLayout(view, view.header, TypeScale::BodyMedium, strong, textWidth);
        float textY = bounds.y + (bounds.height - headline.height()) * 0.5f;
        if (!view.supportingText.empty()) {
            const TextLayout supporting =
                textLayout(view, view.supportingText, TypeScale::BodySmall,
                           SolidBrush{foreground(view, false)}, textWidth);
            const float blockHeight = headline.height() + supporting.height();
            textY = bounds.y + (bounds.height - blockHeight) * 0.5f;
            context.drawText(supporting, Point{x, textY + headline.height()},
                             SolidBrush{foreground(view, false)});
        }
        context.drawText(headline, Point{x, textY}, strong);
    }
    if (!view.trailingText.empty()) {
        const Brush trailingBrush = SolidBrush{foreground(view, false)};
        const TextLayout trailing = textLayout(view, view.trailingText, TypeScale::LabelMedium,
                                               trailingBrush, 0.0f);
        const float trailingX =
            bounds.right() - kHorizontalInset - (view.selected ? kCheckSize + kIconGap : 0.0f) -
            trailing.width();
        context.drawText(trailing,
                         Point{trailingX, bounds.y + (bounds.height - trailing.height()) * 0.5f},
                         trailingBrush);
    }
    if (view.selected && view.enabled && selected > 0.0f) {
        const float checkX = bounds.right() - kHorizontalInset - kCheckSize;
        const float checkY = bounds.y + (bounds.height - kCheckSize) * 0.5f;
        StrokeStyle stroke;
        stroke.width = 2.0f;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = SolidBrush{theme.color(ColorRole::OnPrimaryContainer).withAlpha(selected)};
        context.drawShape(detail::checkMarkPath(Point{checkX, checkY}, kCheckSize),
                          Brush::none(), stroke);
    }
    if (view.enabled) {
        feedback_.paintFocus(context, theme, shape);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<TreeViewItemVisual> createTreeViewItemVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayTreeViewItemVisual>(host);
}

} // namespace jewel::style
