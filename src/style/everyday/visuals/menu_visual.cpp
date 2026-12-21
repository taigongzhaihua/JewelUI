#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 菜单容器（设计 10 §6.3）：浮层表面、OutlineVariant 1 DIP 边框、圆角 8、
// 内边距 4、Level3 阴影；HC 用 Outline 明确边界并关闭阴影。
constexpr float kPadding = 4.0f;
constexpr float kMinWidth = 112.0f;
constexpr float kMaxWidth = 320.0f;

class EverydayMenuVisual final : public MenuVisual {
public:
    explicit EverydayMenuVisual(VisualHost& host) : host_(host) {}

    float shadowBleed() const override;
    Thickness contentPadding() const override;
    Size measure(const MenuView& view, Size available) override;
    Rect submenuAnchor(const MenuView& view, Rect row) override;
    void paint(PaintContext& context, const MenuView& view) override;

private:
    float bleedFor(const Theme& theme) const;
    ColorRole surfaceRole(const Theme& theme) const noexcept;
    Rect cardBounds(const MenuView& view) const;

    VisualHost& host_;
};

float EverydayMenuVisual::bleedFor(const Theme& theme) const {
    return detail::shadowBleed(theme, ElevationLevel::Level3);
}

float EverydayMenuVisual::shadowBleed() const {
    // Level3 的模糊 16 + 偏移 6；HC 由具体主题决定更小的留白。
    return 22.0f;
}

Thickness EverydayMenuVisual::contentPadding() const {
    return Thickness::all(kPadding);
}

ColorRole EverydayMenuVisual::surfaceRole(const Theme& theme) const noexcept {
    return detail::isDark(theme) ? ColorRole::SurfaceBright : ColorRole::SurfaceContainerLowest;
}

Rect EverydayMenuVisual::cardBounds(const MenuView& view) const {
    const float bleed = bleedFor(view.theme);
    return Rect{view.bounds.x + bleed,
                view.bounds.y + bleed,
                (std::max)(view.bounds.width - 2.0f * bleed, 0.0f),
                (std::max)(view.bounds.height - 2.0f * bleed, 0.0f)};
}

Size EverydayMenuVisual::measure(const MenuView& view, Size available) {
    const float bleed = bleedFor(view.theme);
    float cardWidth =
        (std::clamp)(view.contentSize.width + 2.0f * kPadding, kMinWidth, kMaxWidth);
    float cardHeight = view.contentSize.height + 2.0f * kPadding;
    if (std::isfinite(available.width)) {
        cardWidth = (std::min)(cardWidth, (std::max)(available.width - 2.0f * bleed, 1.0f));
    }
    if (std::isfinite(available.height)) {
        cardHeight = (std::min)(cardHeight, (std::max)(available.height - 2.0f * bleed, 1.0f));
    }
    return Size{cardWidth + 2.0f * bleed, cardHeight + 2.0f * bleed};
}

Rect EverydayMenuVisual::submenuAnchor(const MenuView& view, Rect row) {
    if (!(row.height > 0.0f)) {
        return row;
    }
    const Rect card = cardBounds(view);
    return Rect{card.right(), row.y, 0.0f, row.height};
}

void EverydayMenuVisual::paint(PaintContext& context, const MenuView& view) {
    const MenuView& menu = view;
    const auto paintShadow = [&](const Rect& rect) {
        if (!(rect.width > 0.0f) || !(rect.height > 0.0f)) {
            return;
        }
        const Shape surface = detail::roundedRect(host_, menu.theme, rect, ShapeScale::Medium);
        detail::paintElevatedShadow(context, host_, menu.theme, surface, ElevationLevel::Level3);
    };
    const auto paintSurface = [&](const Rect& rect) {
        if (!(rect.width > 0.0f) || !(rect.height > 0.0f)) {
            return;
        }
        const Shape surface = detail::roundedRect(host_, menu.theme, rect, ShapeScale::Medium);
        const Brush background =
            host_.resolveVisualBackground(menu.theme.brush(surfaceRole(menu.theme)));
        if (!background.isNone()) {
            context.drawShape(surface, background);
        }
        const Color borderColor = detail::isHighContrast(menu.theme)
                                      ? menu.theme.color(ColorRole::Outline)
                                      : menu.theme.color(ColorRole::OutlineVariant);
        const BorderStyle border = host_.resolveVisualBorder(detail::uniformBorder(borderColor));
        if (!border.isEmpty()) {
            context.drawBorder(surface, border);
        }
    };
    if (view.groups.empty()) {
        const Rect card = cardBounds(view);
        paintShadow(card);
        paintSurface(card);
        return;
    }
    // 先把所有组的阴影画完再铺卡片，后一组的阴影不会压暗前一组卡片。
    for (const Rect& group : view.groups) {
        paintShadow(group);
    }
    for (const Rect& group : view.groups) {
        paintSurface(group);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<MenuVisual> createMenuVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayMenuVisual>(host);
}

} // namespace jewel::style
