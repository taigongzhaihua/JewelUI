#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <optional>
#include <string_view>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 卡片（设计 10 §7.1）：圆角 8；`outlined`（默认）卡片表面 + 弱边框，
// `filled` 次级表面无边框，`raised` 浮层表面 + 弱边框 + 轻阴影。卡片无交互状态。
enum class Variant : int {
    Outlined = 0,
    Filled = 1,
    Raised = 2,
};

Variant variantOf(const CardView& view) noexcept {
    if (view.variant == "filled") {
        return Variant::Filled;
    }
    if (view.variant == "raised") {
        return Variant::Raised;
    }
    return Variant::Outlined;
}

class EverydayCardVisual final : public CardVisual {
public:
    explicit EverydayCardVisual(VisualHost& host) : host_(host) {}

    Size measure(const CardView& view, Size available, std::optional<Size> content) override;
    void stateChanged(const CardView& view) override;
    void paint(PaintContext& context, const CardView& view) override;

private:
    Shape surface(const CardView& view) const;
    ColorRole containerRole(const CardView& view) const noexcept;
    BorderStyle tokenBorder(const CardView& view) const;

    VisualHost& host_;
};

Shape EverydayCardVisual::surface(const CardView& view) const {
    return detail::roundedRect(host_, view.theme, view.bounds, ShapeScale::Medium);
}

ColorRole EverydayCardVisual::containerRole(const CardView& view) const noexcept {
    switch (variantOf(view)) {
    case Variant::Filled:
        return ColorRole::SurfaceContainerLow;
    case Variant::Raised:
        return detail::isDark(view.theme) ? ColorRole::SurfaceBright
                                          : ColorRole::SurfaceContainerLowest;
    case Variant::Outlined:
        break;
    }
    return ColorRole::SurfaceContainerLowest;
}

BorderStyle EverydayCardVisual::tokenBorder(const CardView& view) const {
    const Variant variant = variantOf(view);
    if (variant == Variant::Filled) {
        return BorderStyle{};
    }
    Color color = view.theme.color(ColorRole::OutlineVariant);
    if (detail::isHighContrast(view.theme)) {
        color = view.theme.color(ColorRole::Outline);
    }
    return detail::uniformBorder(color);
}

Size EverydayCardVisual::measure(const CardView& view,
                                 Size available,
                                 std::optional<Size> content) {
    (void)view;
    (void)available;
    return content.value_or(Size{});
}

void EverydayCardVisual::stateChanged(const CardView& view) {
    (void)view;
}

void EverydayCardVisual::paint(PaintContext& context, const CardView& view) {
    const Shape bounds = surface(view);
    if (variantOf(view) == Variant::Raised) {
        detail::paintElevatedShadow(context, host_, view.theme, bounds,
                                    ElevationLevel::Level1);
    }
    const Brush container =
        host_.resolveVisualBackground(view.theme.brush(containerRole(view)));
    if (!container.isNone()) {
        context.drawShape(bounds, container);
    }
    const BorderStyle border = host_.resolveVisualBorder(tokenBorder(view));
    if (!border.isEmpty()) {
        context.drawBorder(bounds, border);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<CardVisual> createCardVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayCardVisual>(host);
}

} // namespace jewel::style
