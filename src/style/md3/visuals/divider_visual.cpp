#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

namespace jewel::style::md3 {
namespace {

// MD3 分隔线（m3.material.io）：1 DIP 的 `outline-variant`，两端方头、没有圆角；
// `"inset"` 样式让两端各内缩 16 DIP（列表里的缩进分隔线就是这个值）。
constexpr float kThickness = 1.0f;
constexpr float kInset = 16.0f;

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
    // 两端内缩：显式写入优先，否则按样式名取令牌。
    float resolvedInset(const DividerView& view, bool start) const noexcept;
    // 这条线实际占的矩形：沿延伸方向按内缩收窄，横向居中对齐到线宽。
    Rect lineBounds(const DividerView& view) const;

    VisualHost& host_;
};

float Md3DividerVisual::resolvedThickness(const DividerView& view) const noexcept {
    return view.thickness > 0.0f ? view.thickness : kThickness;
}

float Md3DividerVisual::resolvedInset(const DividerView& view, bool start) const noexcept {
    if (view.hasInset) {
        return start ? view.startInset : view.endInset;
    }
    const float inset = view.variant == kInsetVariant ? kInset : 0.0f;
    return inset;
}

Rect Md3DividerVisual::lineBounds(const DividerView& view) const {
    const float thickness = resolvedThickness(view);
    const Rect& bounds = view.bounds;
    if (view.vertical) {
        const float start = resolvedInset(view, true);
        const float end = resolvedInset(view, false);
        return Rect{bounds.x + (bounds.width - thickness) * 0.5f,
                    bounds.y + start,
                    thickness,
                    (std::max)(bounds.height - start - end, 0.0f)};
    }
    const float start = resolvedInset(view, true);
    const float end = resolvedInset(view, false);
    return Rect{bounds.x + start,
                bounds.y + (bounds.height - thickness) * 0.5f,
                (std::max)(bounds.width - start - end, 0.0f),
                thickness};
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
