#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <optional>
#include <string_view>

#include "common.hpp"
#include "feedback.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 卡片（设计 10 §7.1）：圆角 8；三种 variant 都使用带轻微噪点的亚克力
// 表面，让背景透出柔和的模糊色，不叠加装饰渐变。`outlined`（默认）与 `raised`
// 用贴近背景色的细灰线收边，`filled` 无边框，`raised` 另加一层中性轻阴影。
// 默认不可交互；打开交互后叠加与列表项一致的中性状态层、水波纹与焦点环。
constexpr float kCardBorderWidth = 0.75f;
constexpr float kAcrylicBlurRadius = 20.0f;
constexpr float kAcrylicNoiseOpacity = 0.02f;
constexpr float kAcrylicAlphaLight = 0.62f;
constexpr float kAcrylicAlphaDark = 0.58f;
constexpr float kAcrylicFilledAlphaLight = 0.72f;
constexpr float kAcrylicFilledAlphaDark = 0.64f;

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
    explicit EverydayCardVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const CardView& view, Size available, std::optional<Size> content) override;
    Shape surface(const CardView& view) const override;
    void stateChanged(const CardView& view) override;
    void pressed(const CardView& view, Point position) override;
    void released(const CardView& view) override;
    void paint(PaintContext& context, const CardView& view) override;

private:
    ColorRole containerRole(const CardView& view) const noexcept;
    Brush resolvedBackground(const CardView& view) const;
    BorderStyle tokenBorder(const CardView& view) const;

    VisualHost& host_;
    detail::InteractionFeedback feedback_;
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

Brush EverydayCardVisual::resolvedBackground(const CardView& view) const {
    const Theme& theme = view.theme;
    const ColorRole role = containerRole(view);
    if (detail::isHighContrast(theme)) {
        return host_.resolveVisualBackground(SolidBrush{theme.color(role)});
    }
    const bool dark = detail::isDark(theme);
    const float alpha = variantOf(view) == Variant::Filled
                            ? (dark ? kAcrylicFilledAlphaDark : kAcrylicFilledAlphaLight)
                            : (dark ? kAcrylicAlphaDark : kAcrylicAlphaLight);
    AcrylicBrush acrylic;
    acrylic.tint = theme.color(role).withAlpha(alpha);
    acrylic.blurRadius = kAcrylicBlurRadius;
    acrylic.noiseOpacity = kAcrylicNoiseOpacity;
    acrylic.noiseScale = 1.0f;
    acrylic.luminosity = dark ? 0.0f : 0.02f;
    acrylic.saturation = 1.0f;
    acrylic.edge = EdgeMode::Clamp;
    return host_.resolveVisualBackground(Brush{acrylic});
}

BorderStyle EverydayCardVisual::tokenBorder(const CardView& view) const {
    const Variant variant = variantOf(view);
    if (variant == Variant::Filled) {
        return BorderStyle{};
    }
    const Theme& theme = view.theme;
    if (detail::isHighContrast(theme)) {
        return detail::uniformBorder(theme.color(ColorRole::Outline));
    }
    // 边框向页面背景色靠拢，只保留一圈低对比的冷灰轮廓，避免抢过内容。
    const Color line =
        detail::mixColor(theme.color(ColorRole::OutlineVariant), theme.color(ColorRole::Surface),
                         0.62f);
    return detail::uniformBorder(line, kCardBorderWidth);
}

Size EverydayCardVisual::measure(const CardView& view,
                                 Size available,
                                 std::optional<Size> content) {
    (void)view;
    (void)available;
    return content.value_or(Size{});
}

void EverydayCardVisual::stateChanged(const CardView& view) {
    const bool interactive = view.interactive && view.enabled;
    feedback_.stateChanged(view.theme, view.enabled, interactive && view.hovered,
                           interactive && view.pressed, interactive && view.focused);
}

void EverydayCardVisual::pressed(const CardView& view, Point position) {
    if (view.interactive) {
        feedback_.pressed(view.theme, position);
    }
}

void EverydayCardVisual::released(const CardView& view) {
    if (view.interactive) {
        feedback_.released(view.theme);
    }
}

void EverydayCardVisual::paint(PaintContext& context, const CardView& view) {
    const Shape bounds = surface(view);
    if (variantOf(view) == Variant::Raised) {
        detail::paintElevatedShadow(context, host_, view.theme, bounds, ElevationLevel::Level1);
    }
    const Brush background = resolvedBackground(view);
    if (!background.isNone()) {
        context.drawShape(bounds, background);
    }
    const BorderStyle border = host_.resolveVisualBorder(tokenBorder(view));
    if (!border.isEmpty()) {
        context.drawBorder(bounds, border);
    }
    if (view.interactive && view.enabled) {
        const detail::FeedbackColors colors = detail::neutralFeedback(view.theme);
        feedback_.paintStateLayers(context, view.theme, bounds, colors);
        feedback_.paintRipple(context, view.theme, bounds, view.bounds, colors);
        feedback_.paintFocus(context, view.theme, bounds);
    }
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<CardVisual> createCardVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayCardVisual>(host);
}

} // namespace jewel::style
