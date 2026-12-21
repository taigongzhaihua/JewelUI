#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/elevation.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>

namespace jewel::style::md3 {
namespace {

constexpr float kScrimAlpha = 0.32f;
constexpr float kDividerWidth = 1.0f;

// MD3 导航视图：内容底色 `surface`，侧边面板是 `surface-container-low` 表面并在右缘
// 画 1 DIP `outline-variant` 分隔线；浮层打开时加一层 level1 抬升并盖 32% scrim。
class Md3NavigationViewVisual final : public NavigationViewVisual {
public:
    explicit Md3NavigationViewVisual(VisualHost& host) : host_(host) {}

    void paintBackground(PaintContext& context, const NavigationViewView& view) override;
    void paintPane(PaintContext& context, const NavigationViewView& view) override;
    void paintScrim(PaintContext& context, const NavigationViewView& view) override;

private:
    VisualHost& host_;
};

void Md3NavigationViewVisual::paintBackground(PaintContext& context,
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

void Md3NavigationViewVisual::paintPane(PaintContext& context, const NavigationViewView& view) {
    const Rect bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Shape shape = rectShape(bounds);
    if (view.overlay && view.reveal > 0.0f) {
        const ShadowStyle shadow = host_.resolveVisualShadow(
            view.theme.elevation(ElevationLevel::Level1).toShadow());
        if (!shadow.isEmpty()) {
            context.drawShadow(shape, shadow);
        }
    }
    const Brush container =
        host_.resolveVisualBackground(view.theme.brush(ColorRole::SurfaceContainerLow));
    if (!container.isNone()) {
        context.drawShape(shape, container);
    }
    if (bounds.width >= kDividerWidth && bounds.height >= kDividerWidth) {
        const Rect divider =
            view.top ? Rect{bounds.x, bounds.bottom() - kDividerWidth, bounds.width,
                            kDividerWidth}
                     : Rect{bounds.right() - kDividerWidth, bounds.y, kDividerWidth,
                            bounds.height};
        context.drawShape(rectShape(divider),
                          SolidBrush{view.theme.color(ColorRole::OutlineVariant)});
    }
}

void Md3NavigationViewVisual::paintScrim(PaintContext& context, const NavigationViewView& view) {
    const Rect bounds = view.bounds;
    const float reveal = std::clamp(view.reveal, 0.0f, 1.0f);
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f) || !(reveal > 0.0f)) {
        return;
    }
    context.drawShape(
        rectShape(bounds),
        SolidBrush{view.theme.color(ColorRole::Scrim).withAlpha(kScrimAlpha * reveal)});
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<NavigationViewVisual> createNavigationViewVisual(VisualHost& host) {
    return std::make_unique<md3::Md3NavigationViewVisual>(host);
}

} // namespace jewel::style
