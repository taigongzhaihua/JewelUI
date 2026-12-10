#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

namespace jewel::style::md3 {
namespace {

// MD3 的文本块：字体与文字色取字号阶梯上那一级的令牌，正文色是 `on-surface`；
// 装饰线带自己的画刷时用它，否则跟正文同色。
class Md3TextBlockVisual final : public TextBlockVisual {
public:
    explicit Md3TextBlockVisual(VisualHost& host) : host_(host) {}

    TextStyle style(const TextBlockView& view) const override;
    void paint(PaintContext& context, const TextBlockView& view, const TextLayout& layout) override;

private:
    Brush foreground(const TextBlockView& view) const;

    VisualHost& host_;
};

Brush Md3TextBlockVisual::foreground(const TextBlockView& view) const {
    return host_.resolveVisualForeground(view.theme.brush(style::ColorRole::OnSurface));
}

TextStyle Md3TextBlockVisual::style(const TextBlockView& view) const {
    const style::TypeStyle& token = view.theme.typography(view.scale);
    TextStyle result;
    result.font = host_.resolveVisualFont(token.font);
    result.lineHeight = token.lineHeight;
    result.letterSpacing = token.letterSpacing;
    // 只影响绘制，因此不进布局缓存的键；放在这里，`TextLayout::foreground()` 就已经带着
    // 正确的画刷。
    result.foreground = foreground(view);
    return result;
}

void Md3TextBlockVisual::paint(PaintContext& context,
                               const TextBlockView& view,
                               const TextLayout& layout) {
    const Point origin{view.contentBounds.x, view.contentBounds.y};
    const Brush text = foreground(view);
    context.drawText(layout, origin, text);

    // 装饰线是布局空间里的细条：自带画刷的用自己的，否则跟正文同色。
    const TextStyle& decorated = layout.style();
    for (const TextDecorationRect& rule : layout.decorationRects()) {
        const bool own = rule.decoration < decorated.decorations.size() &&
                         !decorated.decorations[rule.decoration].brush.isNone();
        const Brush paint = own ? decorated.decorations[rule.decoration].brush : text;
        context.drawShape(rectShape(Rect{origin.x + rule.bounds.x,
                                         origin.y + rule.bounds.y,
                                         rule.bounds.width,
                                         rule.bounds.height}),
                          paint);
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<TextBlockVisual> createTextBlockVisual(VisualHost& host) {
    return std::make_unique<md3::Md3TextBlockVisual>(host);
}

} // namespace jewel::style
