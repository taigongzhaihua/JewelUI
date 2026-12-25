#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 导航视图（设计 10 §2.3、§7.5）：内容区与标题栏共用 Surface 纯色；侧栏使用
// 略深一档的 SurfaceContainerLow 以色调区分，不画分隔线（HC 保留 Outline 实线）。
// 浮层侧栏带中性 Level1 投影与内缘圆角；遮罩为半透明 Scrim 纯色，不使用背景模糊。
constexpr float kScrimAlphaLight = 0.28f;
constexpr float kScrimAlphaDark = 0.44f;
constexpr float kOverlayRadius = 10.0f;

class EverydayNavigationViewVisual final : public NavigationViewVisual {
public:
    explicit EverydayNavigationViewVisual(VisualHost& host) : host_(host) {}

    void paintBackground(PaintContext& context, const NavigationViewView& view) override;
    void paintPane(PaintContext& context, const NavigationViewView& view) override;
    void paintScrim(PaintContext& context, const NavigationViewView& view) override;

private:
    VisualHost& host_;
};

void EverydayNavigationViewVisual::paintBackground(PaintContext& context,
                                                   const NavigationViewView& view) {
    const Rect bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    detail::paintSurface(context, host_, view.theme, rectShape(bounds), ColorRole::Surface);
}

void EverydayNavigationViewVisual::paintPane(PaintContext& context,
                                             const NavigationViewView& view) {
    const Rect bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    CornerRadii corners{};
    if (view.overlay) {
        corners = view.top ? CornerRadii{0.0f, 0.0f, kOverlayRadius, kOverlayRadius}
                           : CornerRadii{0.0f, kOverlayRadius, kOverlayRadius, 0.0f};
    }
    const Shape shape =
        view.overlay
            ? rectShape(bounds, host_.resolveVisualCorners(corners),
                        host_.resolveVisualSmoothing(CornerSmoothing{}))
            : rectShape(bounds);
    if (view.overlay && view.reveal > 0.0f) {
        detail::paintElevatedShadow(context, host_, view.theme, shape, ElevationLevel::Level1);
    }
    detail::paintSurface(context, host_, view.theme, shape, ColorRole::SurfaceContainerLow);
    if (detail::isHighContrast(view.theme) && bounds.width >= detail::kStroke &&
        bounds.height >= detail::kStroke) {
        const Color line = view.theme.color(ColorRole::Outline);
        const Rect divider =
            view.top ? Rect{bounds.x, bounds.bottom() - detail::kStroke, bounds.width,
                            detail::kStroke}
                     : Rect{bounds.right() - detail::kStroke, bounds.y, detail::kStroke,
                            bounds.height};
        context.drawShape(rectShape(divider), SolidBrush{line});
    }
}

void EverydayNavigationViewVisual::paintScrim(PaintContext& context,
                                              const NavigationViewView& view) {
    const Rect bounds = view.bounds;
    const float reveal = std::clamp(view.reveal, 0.0f, 1.0f);
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f) || !(reveal > 0.0f)) {
        return;
    }
    if (detail::isHighContrast(view.theme)) {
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

std::unique_ptr<NavigationViewVisual> createNavigationViewVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayNavigationViewVisual>(host);
}

} // namespace jewel::style
