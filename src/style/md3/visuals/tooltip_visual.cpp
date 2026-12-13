#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>
#include <string>

namespace jewel::style::md3 {
namespace {

// MD3 提示条（m3.material.io）：`corner-extra-small` 的容器、反色表面，字号用
// `body-small`，内边距是 MD3 给提示条定的 8×4——单行因此正好 16 行高 + 8 = 24 DIP 高。
constexpr float kPaddingX = 8.0f;
constexpr float kPaddingY = 4.0f;

// 折行宽度：最宽 60 个汉字。CJK 字形是全角的，一个字符就是一个 em，所以上限可以直接由
// `body-small` 的字号算出来（60 × 12 = 720 DIP），换字号或换 DPI 时跟着变——写死像素反而
// 会跟主题脱节。PC 上的提示条按内容长，只有超长句子才在这个宽度处折行。
constexpr float kMaxCharacters = 60.0f;

// 阴影能溢出的空间：要盖住 Level2 阴影的最大模糊半径，否则阴影会被窗口边缘切出一条直线。
// 这是绘制用的留白，不是布局间距，因此比视觉上的"间距"大。
constexpr float kShadowBleed = 16.0f;

// 一行文字测量用的样式：字号、行高与字距都来自主题的 `body-small`。
TextStyle labelStyle(const TooltipView& view, VisualHost& host) {
    const style::TypeStyle& label = view.theme.typography(style::TypeScale::BodySmall);
    TextStyle style;
    style.font = host.resolveVisualFont(label.font);
    style.lineHeight = label.lineHeight;
    style.letterSpacing = label.letterSpacing;
    style.wrapping = TextWrapping::Wrap;
    style.foreground = view.theme.brush(style::ColorRole::InverseOnSurface);
    return style;
}

// 提示条的 MD3 外观：反色表面上的一行字，四周一圈柔和阴影。
//
// 没有状态组、没有动画：提示条一出现就该是最终样子，过渡属于"出现/消失"的动效，归浮层
// 自己（`Popup`）而不是逐帧重绘的内容。
class Md3TooltipVisual final : public TooltipVisual {
public:
    explicit Md3TooltipVisual(VisualHost& host) : host_(host) {}

    float shadowBleed() const override { return kShadowBleed; }

    Size measure(const TooltipView& view, Size available) override;
    void paint(PaintContext& context, const TooltipView& view) override;

private:
    // 卡片本体的矩形：整块矩形内缩掉阴影留白。
    Rect cardBounds(const TooltipView& view) const;
    // 文字排得下的宽度上限：60 个汉字，按主题字号算。
    float wrapWidth(const TooltipView& view) const;
    // 文字排得下的宽度：卡片宽度减去左右内边距，再夹到上限。
    float textWidth(const TooltipView& view) const;
    TextLayout labelLayout(const TooltipView& view, float width) const;

    VisualHost& host_;
};

Rect Md3TooltipVisual::cardBounds(const TooltipView& view) const {
    return Rect{view.bounds.x + kShadowBleed,
                view.bounds.y + kShadowBleed,
                (std::max)(view.bounds.width - 2.0f * kShadowBleed, 0.0f),
                (std::max)(view.bounds.height - 2.0f * kShadowBleed, 0.0f)};
}

float Md3TooltipVisual::wrapWidth(const TooltipView& view) const {
    // 60 个汉字宽：字形全角，一个字符就是一个 em，所以直接由 `body-small` 的字号算。
    return kMaxCharacters * view.theme.typography(style::TypeScale::BodySmall).font.size();
}

float Md3TooltipVisual::textWidth(const TooltipView& view) const {
    const Rect card = cardBounds(view);
    // 给排版的宽度必须是有限正值：0 在排版里表示"不限宽"，长句会又铺成一整行。
    // 量的时候按同样的上限折行，画的时候才不会画出与量的时候不一致的行数。
    const float room = (std::min)(card.width - 2.0f * kPaddingX, wrapWidth(view));
    return (std::max)(room, 1.0f);
}

TextLayout Md3TooltipVisual::labelLayout(const TooltipView& view, float width) const {
    return TextLayout::create(view.text, labelStyle(view, host_), width, view.dpiScale);
}

Size Md3TooltipVisual::measure(const TooltipView& view, Size available) {
    // 折行宽度取"60 个汉字"（按主题字号算）。可用宽度更窄时以可用宽度为准——贴到屏幕
    // 边缘还得继续收窄，否则浮层会跑出工作区。
    const float cap = wrapWidth(view);
    float limit = 0.0f;
    if (std::isfinite(available.width)) {
        const float room = available.width - 2.0f * (kShadowBleed + kPaddingX);
        limit = (std::max)(room, 1.0f);
    }
    // 先按给定宽度排；一排的宽度（或自然宽度）超过"一句话"的上限时按上限重排。不能直接
    // 拿上限去排——排版把给定的宽度当成布局宽度回报，短句也会被撑到上限那么宽。
    TextLayout label = labelLayout(view, limit);
    if (label.width() > cap) {
        label = labelLayout(view, cap);
    }
    Size desired{label.width() + 2.0f * (kPaddingX + kShadowBleed),
                 label.height() + 2.0f * (kPaddingY + kShadowBleed)};
    if (std::isfinite(available.height)) {
        desired.height = (std::min)(desired.height, available.height);
    }
    return desired;
}

void Md3TooltipVisual::paint(PaintContext& context, const TooltipView& view) {
    const Rect card = cardBounds(view);
    if (!(card.width > 0.0f) || !(card.height > 0.0f)) {
        return;
    }
    // 圆角取 extra-small：提示条是 MD3 里最小的容器样式。
    const float radius = view.theme.cornerRadius(style::ShapeScale::ExtraSmall);
    const Shape surface =
        rectShape(card, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                  host_.resolveVisualSmoothing(CornerSmoothing{}));
    // 顺序与卡片一致：阴影压在容器下面，否则会把容器自己涂暗。
    // 高度取 level3 而不是 MD3 给提示条写的 level2：那档的模糊半径只有 3 DIP，浅色底上
    // 几乎看不出层次（提示条一浮现，四周就该有一圈柔和的暗边）。
    const ShadowStyle shadow = host_.resolveVisualShadow(
        view.theme.elevation(style::ElevationLevel::Level3).toShadow());
    if (!shadow.isEmpty()) {
        context.drawShadow(surface, shadow);
    }
    context.drawShape(surface, host_.resolveVisualBackground(
                                   view.theme.brush(style::ColorRole::InverseSurface)));
    const TextLayout label = labelLayout(view, textWidth(view));
    // 文字在卡片里居中：一行时看起来像"胶囊里的一行字"，折行时上下的留白也均匀。
    const float textX = card.x + kPaddingX;
    const float textY = card.y + (card.height - label.height()) * 0.5f;
    context.drawText(label, Point{textX, textY}, view.theme.brush(style::ColorRole::InverseOnSurface));
}

} // namespace
} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<TooltipVisual> createTooltipVisual(VisualHost& host) {
    return std::make_unique<md3::Md3TooltipVisual>(host);
}

} // namespace jewel::style
