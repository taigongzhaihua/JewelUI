#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

namespace jewel::style::md3 {
namespace {

// MD3 分隔线（m3.material.io）：1 DIP 的 `outline-variant`，两端方头、没有圆角。
// 两种形态：**通栏**（默认）越过父控件的内边距、一直画到父控件的边；`"inset"` 样式
// 正好落在父控件的内容区里——也就是这条线自己的布局盒，不再外扩。
constexpr float kThickness = 1.0f;

// MD3 认识的两个样式名；其余（含空字符串与写错的名字）都落到通栏。
constexpr std::string_view kInsetVariant = "inset";

class Md3DividerVisual final : public DividerVisual {
public:
    explicit Md3DividerVisual(VisualHost& host) : host_(host) {}

    Size measure(const DividerView& view, Size available) override;
    void paint(PaintContext& context, const DividerView& view) override;

private:
    // 线宽：显式写入优先，否则取令牌。
    float resolvedThickness(const DividerView& view) const noexcept;
    // 通栏时才吃父控件的内边距（按线的方向取对应两边）。
    Thickness resolvedBleed(const DividerView& view) const noexcept;
    // 两端的内缩：显式写入优先；没有写入时通栏与缩进都是 0（缩进靠"不外扩"实现）。
    float resolvedInset(const DividerView& view, bool start) const noexcept;
    // 这条线实际占的矩形：先按通栏外扩，再按内缩收窄，横向居中对齐到线宽。
    Rect lineBounds(const DividerView& view) const;

    VisualHost& host_;
};

float Md3DividerVisual::resolvedThickness(const DividerView& view) const noexcept {
    return view.thickness > 0.0f ? view.thickness : kThickness;
}

Thickness Md3DividerVisual::resolvedBleed(const DividerView& view) const noexcept {
    if (view.variant == kInsetVariant) {
        return {};
    }
    // 线沿哪个方向延伸，就吃掉那个方向两端的内边距；另一侧没有意义。
    return view.vertical
               ? Thickness{0.0f, view.parentPadding.top, 0.0f, view.parentPadding.bottom}
               : Thickness{view.parentPadding.left, 0.0f, view.parentPadding.right, 0.0f};
}

float Md3DividerVisual::resolvedInset(const DividerView& view, bool start) const noexcept {
    if (!view.hasInset) {
        return 0.0f;
    }
    return start ? view.startInset : view.endInset;
}

Rect Md3DividerVisual::lineBounds(const DividerView& view) const {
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

Size Md3DividerVisual::measure(const DividerView& view, Size available) {
    (void)available;
    const float thickness = resolvedThickness(view);
    // 延伸方向给 0：横线横向撑满、竖线纵向撑满，长度由父面板的对齐决定。
    return view.vertical ? Size{thickness, 0.0f} : Size{0.0f, thickness};
}

void Md3DividerVisual::paint(PaintContext& context, const DividerView& view) {
    const Rect line = lineBounds(view);
    if (line.width <= 0.0f || line.height <= 0.0f) {
        return;
    }
    // 方头细线：用矩形而不是圆角形状，1 DIP 的线才不会被圆角吃掉两端。
    const Brush brush =
        host_.resolveVisualBackground(view.theme.brush(style::ColorRole::OutlineVariant));
    if (brush.isNone()) {
        return;
    }
    context.drawShape(rectShape(line, CornerRadii{}, CornerSmoothing{}), brush);
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<DividerVisual> createDividerVisual(VisualHost& host) {
    return std::make_unique<md3::Md3DividerVisual>(host);
}

} // namespace jewel::style
