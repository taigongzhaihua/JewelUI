#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include "common.hpp"

namespace jewel::style::everyday {
namespace {

// Everyday 文本块：字体与文字色取字号阶梯上那一级的令牌，正文色是 `OnSurface`；
// 装饰线带自己的画刷时用它，否则跟正文同色（设计 10 §7.2）。
class EverydayTextBlockVisual final : public TextBlockVisual {
public:
    explicit EverydayTextBlockVisual(VisualHost& host) : host_(host) {}

    TextStyle style(const TextBlockView& view) const override;
    void paint(PaintContext& context,
               const TextBlockView& view,
               const TextLayout& layout) override;

private:
    Brush foreground(const TextBlockView& view) const;

    VisualHost& host_;
};

Brush EverydayTextBlockVisual::foreground(const TextBlockView& view) const {
    return host_.resolveVisualForeground(view.theme.brush(style::ColorRole::OnSurface));
}

TextStyle EverydayTextBlockVisual::style(const TextBlockView& view) const {
    return detail::textStyle(host_, view.theme, view.scale, foreground(view));
}

void EverydayTextBlockVisual::paint(PaintContext& context,
                                    const TextBlockView& view,
                                    const TextLayout& layout) {
    const Point origin{view.contentBounds.x, view.contentBounds.y};
    const Brush text = foreground(view);
    context.drawText(layout, origin, text);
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

} // namespace jewel::style::everyday

namespace jewel::style {

std::unique_ptr<TextBlockVisual> createTextBlockVisual(VisualHost& host) {
    return std::make_unique<everyday::EverydayTextBlockVisual>(host);
}

} // namespace jewel::style
