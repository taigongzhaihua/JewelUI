#include <jewel/style/control_visual.hpp>

#include <jewel/animation/interpolation.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <limits>
#include <vector>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 分段按钮（设计 10 §4.2）：高 32、组边框 1、圆角 6、段间单线；段水平内距
// 12；未选透明，选中 PrimaryContainer 并显示对勾；选中颜色 120ms；状态层与波纹只影响
// 目标段；焦点指示当前段。
constexpr float kMinHeight = 32.0f;
constexpr float kHorizontalPadding = 12.0f;
constexpr float kCheckSize = 14.0f;
constexpr float kCheckGap = 6.0f;
constexpr float kCheckWidth = 2.0f;
constexpr std::int64_t kSelectMs = 180;

class EverydaySegmentedButtonVisual final : public SegmentedButtonVisual {
public:
    explicit EverydaySegmentedButtonVisual(VisualHost& host)
        : host_(host), feedback_(host), selected_(host.createAnimatedValue(0.0f)) {}

    Size measure(const SegmentedButtonView& view, Size available) override;
    Shape surface(const SegmentedButtonView& view) const override;
    void stateChanged(const SegmentedButtonView& view) override;
    void paint(PaintContext& context, const SegmentedButtonView& view) override;
    void pressed(const SegmentedButtonView& view, Point position) override;
    void released(const SegmentedButtonView& view) override;
    int segmentAt(const SegmentedButtonView& view, Point position) const override;

private:
    struct Segment {
        float x = 0.0f;
        float width = 0.0f;
        TextLayout label;
    };
    std::vector<Segment> segmentsFor(const SegmentedButtonView& view, float width) const;
    Color labelColor(const SegmentedButtonView& view, int index, float selected) const;
    void syncSelection(const SegmentedButtonView& view, bool animate);

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
    anim::AnimatedValue<float> selected_;
    int selectedIndexState_ = std::numeric_limits<int>::min();
    int rippleIndex_ = -1;
};

std::vector<EverydaySegmentedButtonVisual::Segment>
EverydaySegmentedButtonVisual::segmentsFor(const SegmentedButtonView& view, float width) const {
    std::vector<Segment> result;
    if (view.items.empty() || !(width > 0.0f)) {
        return result;
    }
    const float count = static_cast<float>(view.items.size());
    const float segmentWidth = width / count;
    float x = view.bounds.x;
    for (const std::string& label : view.items) {
        TextStyle style = detail::textStyle(host_, view.theme, TypeScale::LabelLarge,
                                            SolidBrush{view.theme.color(ColorRole::OnSurface)});
        style.wrapping = TextWrapping::NoWrap;
        TextLayout text = TextLayout::create(label, style, 0.0f, view.dpiScale);
        result.push_back(Segment{x, segmentWidth, std::move(text)});
        x += segmentWidth;
    }
    return result;
}

Color EverydaySegmentedButtonVisual::labelColor(const SegmentedButtonView& view,
                                                int index,
                                                float selected) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return detail::disabledText(theme);
    }
    const bool isSelected = index == view.selectedIndex;
    const Color idle = theme.color(ColorRole::OnSurface);
    const Color active = theme.color(ColorRole::OnPrimaryContainer);
    return isSelected ? anim::Lerp<Color>{}(idle, active, selected) : idle;
}

Shape EverydaySegmentedButtonVisual::surface(const SegmentedButtonView& view) const {
    return detail::roundedRect(host_, view.theme, view.bounds, ShapeScale::Small);
}

Size EverydaySegmentedButtonVisual::measure(const SegmentedButtonView& view, Size available) {
    float total = 0.0f;
    float maxHeight = kMinHeight;
    for (const std::string& label : view.items) {
        TextStyle style = detail::textStyle(host_, view.theme, TypeScale::LabelLarge,
                                            SolidBrush{view.theme.color(ColorRole::OnSurface)});
        style.wrapping = TextWrapping::NoWrap;
        const TextLayout text = TextLayout::create(label, style, 0.0f, view.dpiScale);
        total += text.width() + 2.0f * kHorizontalPadding +
                 (view.selectedIndex >= 0 ? kCheckSize + kCheckGap : 0.0f);
        maxHeight = (std::max)(maxHeight, text.height() + 12.0f);
    }
    if (view.items.empty()) {
        total = 2.0f * kHorizontalPadding;
    }
    if (std::isfinite(available.width)) {
        total = (std::min)(total, (std::max)(available.width, 0.0f));
    }
    return Size{total, maxHeight};
}

int EverydaySegmentedButtonVisual::segmentAt(const SegmentedButtonView& view,
                                             Point position) const {
    if (view.items.empty() || !view.bounds.contains(position)) {
        return -1;
    }
    const float count = static_cast<float>(view.items.size());
    const float segmentWidth = view.bounds.width / count;
    if (!(segmentWidth > 0.0f)) {
        return -1;
    }
    const int index = static_cast<int>((position.x - view.bounds.x) / segmentWidth);
    return std::clamp(index, 0, static_cast<int>(view.items.size()) - 1);
}

void EverydaySegmentedButtonVisual::syncSelection(const SegmentedButtonView& view,
                                                  bool animate) {
    if (selectedIndexState_ == view.selectedIndex) {
        return;
    }
    const bool first = selectedIndexState_ == std::numeric_limits<int>::min();
    selectedIndexState_ = view.selectedIndex;
    const float target = view.selectedIndex >= 0 ? 1.0f : 0.0f;
    if (first || !animate) {
        selected_.set(target);
        return;
    }
    if (view.selectedIndex >= 0) {
        selected_.set(0.0f);
    }
    host_.animateVisual(anim::tween(selected_, target,
                                    detail::scaledDuration(view.theme, kSelectMs),
                                    detail::kEaseOutQuint));
}

void EverydaySegmentedButtonVisual::stateChanged(const SegmentedButtonView& view) {
    feedback_.stateChanged(view.theme, view.enabled, view.hoveredIndex >= 0,
                           view.pressedIndex >= 0, view.focused);
    syncSelection(view, true);
}

void EverydaySegmentedButtonVisual::pressed(const SegmentedButtonView& view, Point position) {
    int index = segmentAt(view, position);
    if (index < 0) {
        index = view.pressedIndex;
    }
    rippleIndex_ = index;
    feedback_.pressed(view.theme, position);
}

void EverydaySegmentedButtonVisual::released(const SegmentedButtonView& view) {
    feedback_.released(view.theme);
}

void EverydaySegmentedButtonVisual::paint(PaintContext& context,
                                          const SegmentedButtonView& view) {
    const Rect& bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Theme& theme = view.theme;
    syncSelection(view, false);
    const Shape group = surface(view);
    if (!view.enabled) {
        const Brush disabled =
            host_.resolveVisualBackground(SolidBrush{detail::disabledBackground(theme)});
        if (!disabled.isNone()) {
            context.drawShape(group, disabled);
        }
    } else {
        detail::paintSurface(context, host_, theme, group, ColorRole::SurfaceContainerLowest);
    }
    const std::vector<Segment> segments = segmentsFor(view, bounds.width);
    const float selected = std::clamp(selected_.get(), 0.0f, 1.0f);
    const int activeIndex = view.pressedIndex >= 0 ? view.pressedIndex : view.hoveredIndex;
    for (int index = 0; index < static_cast<int>(segments.size()); ++index) {
        const Rect segmentRect{segments[index].x, bounds.y, segments[index].width, bounds.height};
        const Shape segmentShape = detail::roundedRect(host_, segmentRect, 5.0f);
        if (index == view.selectedIndex && view.enabled) {
            const Color fill = theme.color(ColorRole::PrimaryContainer).withAlpha(selected);
            context.drawShape(segmentShape, SolidBrush{fill});
        }
        const detail::FeedbackColors colors =
            index == view.selectedIndex ? detail::selectedFeedback(theme)
                                        : detail::neutralFeedback(theme);
        if (view.enabled && index == activeIndex) {
            feedback_.paintStateLayers(context, theme, segmentShape, colors);
        }
        if (view.enabled && index == rippleIndex_) {
            feedback_.paintRipple(context, theme, segmentShape, segmentRect, colors);
        }
        if (index > 0) {
            const Color divider = view.enabled ? theme.color(ColorRole::OutlineVariant)
                                               : detail::disabledBorder(theme);
            context.drawShape(
                rectShape(Rect{segmentRect.x - 0.5f, bounds.y + 6.0f, 1.0f,
                               (std::max)(bounds.height - 12.0f, 0.0f)},
                          CornerRadii{}, CornerSmoothing{}),
                SolidBrush{divider});
        }
        const Color tint = labelColor(view, index, selected);
        const float markWidth = index == view.selectedIndex && view.enabled
                                    ? kCheckSize + kCheckGap
                                    : 0.0f;
        const float innerWidth = (std::max)(segmentRect.width - 2.0f * kHorizontalPadding, 0.0f);
        const float inkWidth = (std::min)(segments[index].label.width(), innerWidth);
        const float groupWidth = markWidth + inkWidth;
        const float start = segmentRect.x + (segmentRect.width - groupWidth) * 0.5f;
        if (markWidth > 0.0f) {
            StrokeStyle stroke;
            stroke.width = kCheckWidth;
            stroke.cap = LineCap::Round;
            stroke.join = LineJoin::Round;
            stroke.brush = SolidBrush{tint.withAlpha(tint.a * selected)};
            const float y = bounds.y + (bounds.height - kCheckSize) * 0.5f;
            context.drawShape(detail::checkMarkPath(Point{start, y}, kCheckSize), Brush::none(),
                              stroke);
        }
        TextStyle style = detail::textStyle(host_, theme, TypeScale::LabelLarge,
                                            SolidBrush{tint});
        style.wrapping = TextWrapping::NoWrap;
        const TextLayout label = TextLayout::create(view.items[index], style, innerWidth, view.dpiScale);
        context.drawText(label,
                         Point{start + markWidth,
                               bounds.y + (bounds.height - label.height()) * 0.5f},
                         SolidBrush{tint});
    }
    const Color borderColor =
        !view.enabled ? detail::disabledBorder(theme) : theme.color(ColorRole::Outline);
    BorderStyle border = detail::uniformBorder(borderColor, detail::kStroke);
    if (const BorderStyle resolved = host_.resolveVisualBorder(border); !resolved.isEmpty()) {
        context.drawBorder(group, resolved);
    }
    if (view.enabled && view.focused && view.selectedIndex >= 0 &&
        view.selectedIndex < static_cast<int>(segments.size())) {
        const Rect focusRect{segments[view.selectedIndex].x, bounds.y,
                             segments[view.selectedIndex].width, bounds.height};
        const Shape focusShape = detail::roundedRect(host_, focusRect, 5.0f);
        feedback_.paintFocus(context, theme, focusShape);
    } else if (view.enabled && view.focused) {
        feedback_.paintFocus(context, theme, group);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<SegmentedButtonVisual> createSegmentedButtonVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydaySegmentedButtonVisual>(host);
}

} // namespace jewel::style
