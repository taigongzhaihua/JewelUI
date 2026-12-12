#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>

namespace jewel::style::md3 {
namespace {

// MD3 列表的分隔线：1 DIP 的 `outline-variant`，两端各内缩 16 DIP（与列表项的
// 左右内边距对齐，所以线看起来从文字那一列开始）。
constexpr float kThickness = 1.0f;
constexpr float kInset = 16.0f;

// MD3 的列表容器外观：没有容器色、没有状态层，只有相邻项之间那条细线。
class Md3ListVisual final : public ListVisual {
public:
    float separatorThickness(const ListView& view) const override;
    void paintSeparator(PaintContext& context, const ListView& view, Rect gap) const override;
};

float Md3ListVisual::separatorThickness(const ListView& view) const {
    (void)view;
    return kThickness;
}

void Md3ListVisual::paintSeparator(PaintContext& context,
                                   const ListView& view,
                                   Rect gap) const {
    const float width = gap.width - 2.0f * kInset;
    if (gap.height <= 0.0f || width <= 0.0f) {
        return;
    }
    // 方头细线、在带子里居中：1 DIP 的圆角矩形两端会被圆弧吃掉半个像素，看着像虚线。
    const Rect line{gap.x + kInset, gap.y + (gap.height - kThickness) * 0.5f, width, kThickness};
    context.drawShape(rectShape(line, CornerRadii{}, CornerSmoothing{}),
                      view.theme.brush(style::ColorRole::OutlineVariant));
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ListVisual> createListVisual() {
    return std::make_unique<md3::Md3ListVisual>();
}

} // namespace jewel::style
