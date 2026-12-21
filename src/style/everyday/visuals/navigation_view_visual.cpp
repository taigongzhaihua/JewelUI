#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 导航视图（设计 10 §2.3、§7.5）：内容底色 Surface，侧栏 SurfaceVariant，
// 内缘 1 DIP OutlineVariant 分隔线；浮层打开时加 Level1 抬升与遮罩。
constexpr float kScrimAlphaLight = 0.40f;
constexpr float kScrimAlphaDark = 0.60f;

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
    const Brush container =
        host_.resolveVisualBackground(view.theme.brush(ColorRole::Surface));
    if (!container.isNone()) {
        context.drawShape(rectShape(bounds), container);
    }
}

void EverydayNavigationViewVisual::paintPane(PaintContext& context,
                                             const NavigationViewView& view) {
    const Rect bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Shape shape = rectShape(bounds);
    if (view.overlay && view.reveal > 0.0f) {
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
    if (bounds.width >= detail::kStroke && bounds.height >= detail::kStroke) {
        const Color line = detail::isHighContrast(view.theme)
                               ? view.theme.color(ColorRole::Outline)
                               : view.theme.color(ColorRole::OutlineVariant);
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
    const float alpha = detail::isDark(view.theme) ? kScrimAlphaDark : kScrimAlphaLight;
    context.drawShape(
        rectShape(bounds),
        SolidBrush{view.theme.color(ColorRole::Scrim).withAlpha(alpha * reveal)});
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<NavigationViewVisual> createNavigationViewVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayNavigationViewVisual>(host);
}

} // namespace jewel::style
