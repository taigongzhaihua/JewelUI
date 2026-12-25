#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <string_view>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 分隔线（设计 10 §7.1）：`strong` 用 Outline；其余（空、`full` 与未知名称）
// 是通栏 OutlineVariant，越过父控件内边距画到父控件边缘；`inset` 落在父控件内容区
// 内，不额外内缩，显式 `inset()` 才继续收窄。
constexpr std::string_view kInsetVariant = "inset";
constexpr std::string_view kStrongVariant = "strong";

enum class Variant : int {
    Full = 0,
    Inset = 1,
    Strong = 2,
};

Variant variantOf(const DividerView& view) noexcept {
    if (view.variant == kInsetVariant) {
        return Variant::Inset;
    }
    if (view.variant == kStrongVariant) {
        return Variant::Strong;
    }
    return Variant::Full;
}

class EverydayDividerVisual final : public DividerVisual {
public:
    explicit EverydayDividerVisual(VisualHost& host) : host_(host) {}

    Size measure(const DividerView& view, Size available) override;
    void paint(PaintContext& context, const DividerView& view) override;

private:
    float resolvedThickness(const DividerView& view) const noexcept;
    Thickness resolvedBleed(const DividerView& view) const noexcept;
    float resolvedInset(const DividerView& view, bool start) const noexcept;
    Rect lineBounds(const DividerView& view) const;

    VisualHost& host_;
};

float EverydayDividerVisual::resolvedThickness(const DividerView& view) const noexcept {
    return view.thickness > 0.0f ? view.thickness : detail::kStroke;
}

Thickness EverydayDividerVisual::resolvedBleed(const DividerView& view) const noexcept {
    if (variantOf(view) == Variant::Inset) {
        return {};
    }
    return view.vertical
               ? Thickness{0.0f, view.parentPadding.top, 0.0f, view.parentPadding.bottom}
               : Thickness{view.parentPadding.left, 0.0f, view.parentPadding.right, 0.0f};
}

float EverydayDividerVisual::resolvedInset(const DividerView& view, bool start) const noexcept {
    if (!view.hasInset) {
        return 0.0f;
    }
    return start ? view.startInset : view.endInset;
}

Rect EverydayDividerVisual::lineBounds(const DividerView& view) const {
    const float thickness = resolvedThickness(view);
    const Rect& bounds = view.bounds;
    const Thickness bleed = resolvedBleed(view);
    if (view.vertical) {
        const float start = resolvedInset(view, true);
        const float end = resolvedInset(view, false);
        const float top = -bleed.top + start;
        const float length = bounds.height + bleed.top + bleed.bottom - start - end;
        return Rect{bounds.x + (bounds.width - thickness) * 0.5f, bounds.y + top, thickness,
                    (std::max)(length, 0.0f)};
    }
    const float start = resolvedInset(view, true);
    const float end = resolvedInset(view, false);
    const float left = -bleed.left + start;
    const float length = bounds.width + bleed.left + bleed.right - start - end;
    return Rect{bounds.x + left, bounds.y + (bounds.height - thickness) * 0.5f,
                (std::max)(length, 0.0f), thickness};
}

Size EverydayDividerVisual::measure(const DividerView& view, Size available) {
    (void)available;
    const float thickness = resolvedThickness(view);
    return view.vertical ? Size{thickness, 0.0f} : Size{0.0f, thickness};
}

void EverydayDividerVisual::paint(PaintContext& context, const DividerView& view) {
    const Rect line = lineBounds(view);
    if (line.width <= 0.0f || line.height <= 0.0f) {
        return;
    }
    const ColorRole role = variantOf(view) == Variant::Strong ? ColorRole::Outline
                                                              : ColorRole::OutlineVariant;
    Brush brush = host_.resolveVisualBackground(Brush::none());
    if (brush.isNone()) {
        brush = SolidBrush{view.theme.color(role)};
    }
    if (brush.isNone()) {
        return;
    }
    context.drawShape(rectShape(line, CornerRadii{}, CornerSmoothing{}), brush);
}

} // namespace

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<DividerVisual> createDividerVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayDividerVisual>(host);
}

} // namespace jewel::style
