#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 拆分视图（设计 10 §7.5）：内容背景 Surface，面板 SurfaceVariant，
// 分隔线 OutlineVariant 1 DIP；模态遮罩浅色 0.40、深色 0.60，HC 不依赖半透明遮罩。
constexpr float kScrimAlphaLight = 0.40f;
constexpr float kScrimAlphaDark = 0.60f;

class EverydaySplitViewVisual final : public SplitViewVisual {
public:
    explicit EverydaySplitViewVisual(VisualHost& host) : host_(host) {}

    void paintPane(PaintContext& context, const SplitViewView& view) override;
    void paintScrim(PaintContext& context, const SplitViewView& view) override;

private:
    VisualHost& host_;
};

void EverydaySplitViewVisual::paintPane(PaintContext& context, const SplitViewView& view) {
    const Rect bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Shape shape = rectShape(bounds);
    if (view.overlay) {
        const ShadowStyle shadow =
            host_.resolveVisualShadow(detail::elevatedShadow(view.theme, ElevationLevel::Level1));
        if (!shadow.isEmpty()) {
            context.drawShadow(shape, shadow);
        }
    }
    const Brush container =
        host_.resolveVisualBackground(view.theme.brush(ColorRole::SurfaceVariant));
    if (!container.isNone()) {
        context.drawShape(shape, container);
    }
    const float dividerX = view.paneOnRight ? bounds.x : bounds.right() - detail::kStroke;
    if (bounds.width >= detail::kStroke) {
        const Color line = detail::isHighContrast(view.theme)
                               ? view.theme.color(ColorRole::Outline)
                               : view.theme.color(ColorRole::OutlineVariant);
        context.drawShape(rectShape(Rect{dividerX, bounds.y, detail::kStroke, bounds.height}),
                          SolidBrush{line});
    }
}

void EverydaySplitViewVisual::paintScrim(PaintContext& context, const SplitViewView& view) {
    const Rect bounds = view.bounds;
    const float reveal = std::clamp(view.reveal, 0.0f, 1.0f);
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f) || !(reveal > 0.0f)) {
        return;
    }
    if (detail::isHighContrast(view.theme)) {
        // HC 靠实线边界表达模态区域，不靠半透明遮罩区分。
        context.drawShape(rectShape(bounds),
                          SolidBrush{view.theme.color(ColorRole::Surface)});
        return;
    }
    const float alpha = detail::isDark(view.theme) ? kScrimAlphaDark : kScrimAlphaLight;
    context.drawShape(
        rectShape(bounds),
        SolidBrush{view.theme.color(ColorRole::Scrim).withAlpha(alpha * reveal)});
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<SplitViewVisual> createSplitViewVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydaySplitViewVisual>(host);
}

} // namespace jewel::style
