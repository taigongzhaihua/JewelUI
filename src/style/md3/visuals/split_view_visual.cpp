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

// MD3 的拆分视图：面板是一块 `surface-container-low` 表面，内缘画 1 DIP
// `outline-variant` 分隔线；浮层打开时加一层 level1 抬升并盖一层 32% scrim。
class Md3SplitViewVisual final : public SplitViewVisual {
public:
    explicit Md3SplitViewVisual(VisualHost& host) : host_(host) {}

    void paintPane(PaintContext& context, const SplitViewView& view) override;
    void paintScrim(PaintContext& context, const SplitViewView& view) override;

private:
    VisualHost& host_;
};

void Md3SplitViewVisual::paintPane(PaintContext& context, const SplitViewView& view) {
    const Rect bounds = view.bounds;
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return;
    }
    const Shape shape = rectShape(bounds);
    if (view.overlay) {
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
    const float dividerX = view.paneOnRight ? bounds.x : bounds.x + bounds.width - kDividerWidth;
    if (bounds.width >= kDividerWidth) {
        context.drawShape(
            rectShape(Rect{dividerX, bounds.y, kDividerWidth, bounds.height}),
            SolidBrush{view.theme.color(ColorRole::OutlineVariant)});
    }
}

void Md3SplitViewVisual::paintScrim(PaintContext& context, const SplitViewView& view) {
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

std::unique_ptr<SplitViewVisual> createSplitViewVisual(VisualHost& host) {
    return std::make_unique<md3::Md3SplitViewVisual>(host);
}

} // namespace jewel::style
