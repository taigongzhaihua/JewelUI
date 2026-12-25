#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <optional>

#include "interaction_feedback.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 卡片（m3.material.io）：三种样式共用 `corner-medium`（12 DIP）与 1 DIP 的轮廓，
// 只有容器角色与高度层级不同——填充最高、抬升最低、描边直接坐在表面上。
constexpr float kOutlineWidth = 1.0f;

// MD3 的三个卡片样式名，由本包解释；框架不认识它们。
enum class Variant : int {
    Filled = 0,
    Elevated = 1,
    Outlined = 2,
};

Variant variantOf(const CardView& view) noexcept {
    if (view.variant == "elevated") {
        return Variant::Elevated;
    }
    if (view.variant == "outlined") {
        return Variant::Outlined;
    }
    // "filled"、空字符串与不认识的名字都落到默认样式。
    return Variant::Filled;
}

// MD3 的卡片外观：一块中等圆角的容器，加上样式名给的填充、轮廓与高度层级。
//
// 卡片没有交互，因此这里没有锚定变量、也没有过渡：每次绘制都按当前快照直接算。
class Md3CardVisual final : public CardVisual {
public:
    explicit Md3CardVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const CardView& view, Size available, std::optional<Size> content) override;
    // 容器轮廓：四种圆角共用 `corner-medium`，显式覆盖仍由宿主合并。
    Shape surface(const CardView& view) const override;
    void stateChanged(const CardView& view) override;
    void pressed(const CardView& view, Point position) override;
    void released(const CardView& view) override;
    void paint(PaintContext& context, const CardView& view) override;

private:
    Brush resolvedBackground(const CardView& view) const;
    // 样式名给的轮廓令牌；空表示没有轮廓。
    BorderStyle tokenBorder(const CardView& view) const;
    // 样式名给的高度层级；只有抬升式有阴影。
    ShadowStyle tokenShadow(const CardView& view) const;

    VisualHost& host_;
    InteractionFeedback feedback_;
};

Shape Md3CardVisual::surface(const CardView& view) const {
    const float radius = view.theme.cornerRadius(style::ShapeScale::Medium);
    return rectShape(view.bounds, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Brush Md3CardVisual::resolvedBackground(const CardView& view) const {
    switch (variantOf(view)) {
    case Variant::Filled:
        return host_.resolveVisualBackground(
            view.theme.brush(style::ColorRole::SurfaceContainerHighest));
    case Variant::Elevated:
        return host_.resolveVisualBackground(
            view.theme.brush(style::ColorRole::SurfaceContainerLow));
    case Variant::Outlined:
        return host_.resolveVisualBackground(view.theme.brush(style::ColorRole::Surface));
    }
    return host_.resolveVisualBackground(
        view.theme.brush(style::ColorRole::SurfaceContainerHighest));
}

BorderStyle Md3CardVisual::tokenBorder(const CardView& view) const {
    if (variantOf(view) != Variant::Outlined) {
        return BorderStyle{};
    }
    // MD3：描边式卡片是 1 DIP 的 `outline-variant`，没有状态色可换。
    BorderStyle outline;
    for (const BorderEdge edge :
         {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
        outline.edge(edge).width = kOutlineWidth;
        outline.edge(edge).brush = SolidBrush{view.theme.color(style::ColorRole::OutlineVariant)};
    }
    return outline;
}

ShadowStyle Md3CardVisual::tokenShadow(const CardView& view) const {
    if (variantOf(view) != Variant::Elevated) {
        return ShadowStyle{};
    }
    // 抬升式静止就是 level1；填充式与描边式没有阴影。
    return view.theme.elevation(style::ElevationLevel::Level1).toShadow();
}

Size Md3CardVisual::measure(const CardView& view,
                            Size available,
                            std::optional<Size> content) {
    (void)view;
    (void)available;
    // 卡片没有自己的最小尺寸：内边距由控件给出，期望尺寸就是内容的尺寸。
    return content.value_or(Size{});
}

void Md3CardVisual::stateChanged(const CardView& view) {
    const bool interactive = view.interactive && view.enabled;
    feedback_.stateChanged(view.theme, interactive && view.hovered,
                           interactive && view.pressed, interactive && view.focused);
}

void Md3CardVisual::pressed(const CardView& view, Point position) {
    if (view.interactive) {
        feedback_.pressed(position);
    }
}

void Md3CardVisual::released(const CardView& view) {
    if (view.interactive) {
        feedback_.released();
    }
}

void Md3CardVisual::paint(PaintContext& context, const CardView& view) {
    const Shape bounds = surface(view);
    // 高度层级先画：阴影必须压在容器**下面**，否则会把卡片自己涂暗（与边框、按钮
    // 同一顺序）。显式 `shadow()` 仍然优先。
    const ShadowStyle shadow = host_.resolveVisualShadow(tokenShadow(view));
    if (!shadow.isEmpty()) {
        context.drawShadow(bounds, shadow);
    }
    const Brush container = resolvedBackground(view);
    if (!container.isNone()) {
        context.drawShape(bounds, container);
    }
    // 样式名给的轮廓（目前只有描边式有）；显式 `border()` 覆盖它。
    const BorderStyle border = host_.resolveVisualBorder(tokenBorder(view));
    if (!border.isEmpty()) {
        context.drawBorder(bounds, border);
    }
    if (view.interactive && view.enabled) {
        const Color tint = view.theme.color(style::ColorRole::OnSurface);
        feedback_.paintStateLayers(context, bounds, tint);
        feedback_.paintRipple(context, bounds, view.bounds, tint);
        feedback_.paintFocus(context, view.theme, bounds, 3.5f);
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<CardVisual> createCardVisual(VisualHost& host) {
    return std::make_unique<md3::Md3CardVisual>(host);
}

} // namespace jewel::style
