#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 拆分视图（设计 10 §7.5）：内容背景 Surface；内嵌面板用略深一档的
// SurfaceContainerLow 以色调区分、不画分隔线（HC 保留 Outline 实线）；覆盖面板使用
// 浮起的纯色表面、内缘圆角与中性 Level1 投影；遮罩为半透明 Scrim 纯色（浅色 0.28、
// 深色 0.44），不使用背景模糊。
constexpr float kScrimAlphaLight = 0.28f;
constexpr float kScrimAlphaDark = 0.44f;
constexpr float kOverlayRadius = 10.0f;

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
    CornerRadii corners{};
    if (view.overlay) {
        corners = view.paneOnRight
                      ? CornerRadii{kOverlayRadius, 0.0f, 0.0f, kOverlayRadius}
                      : CornerRadii{0.0f, kOverlayRadius, kOverlayRadius, 0.0f};
    }
    const Shape shape =
        view.overlay
            ? rectShape(bounds, host_.resolveVisualCorners(corners),
                        host_.resolveVisualSmoothing(CornerSmoothing{}))
            : rectShape(bounds);
    if (view.overlay) {
        detail::paintElevatedShadow(context, host_, view.theme, shape, ElevationLevel::Level1);
    }
    const ColorRole role =
        view.overlay
            ? (detail::isDark(view.theme) ? ColorRole::SurfaceContainer
                                          : ColorRole::SurfaceContainerLowest)
            : ColorRole::SurfaceContainerLow;
    detail::paintSurface(context, host_, view.theme, shape, role);
    if (detail::isHighContrast(view.theme) && bounds.width >= detail::kStroke) {
        const float dividerX =
            view.paneOnRight ? bounds.x : bounds.right() - detail::kStroke;
        context.drawShape(
            rectShape(Rect{dividerX, bounds.y, detail::kStroke, bounds.height}),
            SolidBrush{view.theme.color(ColorRole::Outline)});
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
    const float alpha = (detail::isDark(view.theme) ? kScrimAlphaDark : kScrimAlphaLight) * reveal;
    context.drawShape(rectShape(bounds),
                      SolidBrush{view.theme.color(ColorRole::Scrim).withAlpha(alpha)});
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<SplitViewVisual> createSplitViewVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydaySplitViewVisual>(host);
}

} // namespace jewel::style
