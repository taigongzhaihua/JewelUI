#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 标签项（设计 10 §6.2）：最小高 36、水平内距 12、间距 2；Rest 透明/次要文字，
// hover 中性状态层，selected 用表面/主文字，pressed 状态层及波纹，焦点环独立。
// selected 的选中背景与底部共享指示条由 `TabBackgroundVisual` 在标签项下方统一绘制，
// 标签项本身保持透明，避免不透明填充盖住指示条。
constexpr float kMinHeight = 36.0f;
constexpr float kHorizontalPadding = 12.0f;
constexpr float kMinWidth = 64.0f;

class EverydayTabItemVisual final : public TabItemVisual {
public:
    explicit EverydayTabItemVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const TabItemView& view, Size available) override;
    void stateChanged(const TabItemView& view) override;
    void pressed(const TabItemView& view, Point position) override;
    void released() override;
    void paint(PaintContext& context, const TabItemView& view) override;

private:
    Color foregroundColor(const TabItemView& view) const;
    TextLayout labelLayout(const TabItemView& view, float width) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
    const Theme* lastTheme_ = nullptr;
};

Color EverydayTabItemVisual::foregroundColor(const TabItemView& view) const {
    if (!view.enabled) {
        return detail::disabledText(view.theme);
    }
    return view.theme
        .color(view.selected ? ColorRole::OnSurface : ColorRole::OnSurfaceVariant);
}

TextLayout EverydayTabItemVisual::labelLayout(const TabItemView& view, float width) const {
    TextStyle style = detail::textStyle(host_, view.theme, TypeScale::LabelLarge,
                                        SolidBrush{foregroundColor(view)});
    style.wrapping = TextWrapping::NoWrap;
    return TextLayout::create(view.header, style, width, view.dpiScale);
}

Size EverydayTabItemVisual::measure(const TabItemView& view, Size available) {
    const TextLayout natural = labelLayout(view, 0.0f);
    const float desiredWidth =
        (std::max)(natural.width() + 2.0f * kHorizontalPadding, kMinWidth);
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    const float width = bounded > 0.0f ? (std::min)(desiredWidth, bounded) : desiredWidth;
    const float height = (std::max)(kMinHeight, natural.height() + 12.0f);
    return Size{width, height};
}

void EverydayTabItemVisual::stateChanged(const TabItemView& view) {
    lastTheme_ = &view.theme;
    feedback_.stateChanged(view.theme, view.enabled, view.hovered, view.pressed, view.focused);
}

void EverydayTabItemVisual::pressed(const TabItemView& view, Point position) {
    feedback_.pressed(view.theme, position);
}

void EverydayTabItemVisual::released() {
    if (lastTheme_ != nullptr) {
        feedback_.released(*lastTheme_);
    }
}

void EverydayTabItemVisual::paint(PaintContext& context, const TabItemView& view) {
    const Shape surface = detail::roundedRect(host_, view.theme, view.bounds, ShapeScale::Small);
    const detail::FeedbackColors colors = detail::selectedFeedback(view.theme);
    if (view.enabled) {
        feedback_.paintStateLayers(context, view.theme, surface, colors);
        feedback_.paintRipple(context, view.theme, surface, view.bounds, colors);
    }
    if (!view.header.empty()) {
        const float innerWidth =
            (std::max)(view.bounds.width - 2.0f * kHorizontalPadding, 0.0f);
        const TextLayout label = labelLayout(view, innerWidth);
        const TextLayout natural = labelLayout(view, 0.0f);
        const float inkWidth = (std::min)(natural.width(), innerWidth);
        const Point origin{view.bounds.x + (view.bounds.width - inkWidth) * 0.5f,
                           view.bounds.y +
                               (std::max)((view.bounds.height - label.height()) * 0.5f, 0.0f)};
        context.drawText(label, origin, SolidBrush{foregroundColor(view)});
    }
    if (view.enabled) {
        feedback_.paintFocus(context, view.theme, surface);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<TabItemVisual> createTabItemVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayTabItemVisual>(host);
}

} // namespace jewel::style
