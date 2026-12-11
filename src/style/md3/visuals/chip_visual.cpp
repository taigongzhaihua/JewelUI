#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>

#include "focus_ring.hpp"
#include "interaction_feedback.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 芯片几何（`md.comp.assist-chip` / `filter-chip`）：容器 32 DIP、`corner-small`
// 8 DIP（走主题形状 token）、水平内边距 16 DIP。
constexpr float kHorizontalPadding = 16.0f;
constexpr float kVerticalPadding = 8.0f;
constexpr float kMinHeight = 32.0f;

// 选中时在标签前画一个 16 DIP 见方的对勾，再留 8 DIP 间距。对勾是包自己画的路径，
// 没有资源也没有图标系统（一个图标系统会把整个芯片拖成"必须带图片"）。
constexpr float kCheckSize = 16.0f;
constexpr float kCheckGap = 8.0f;
constexpr float kCheckWidth = 2.0f;

// 轮廓宽度：MD3 `outline-width` 是 1 DIP。
constexpr float kOutlineWidth = 1.0f;

// 焦点环外扩与按钮同值（规格 2 DIP，取 3.5 让带宽的两条边落在整设备像素上）。
constexpr float kFocusRingOffset = 3.5f;

// MD3 禁用态：容器与轮廓 `on-surface` 12%、标签与对勾 38%，与按钮同一组 alpha。
constexpr float kDisabledContainerAlpha = 0.12f;
constexpr float kDisabledContentAlpha = 0.38f;

// MD3 的两个芯片样式名。`"filter"` 的"可切换"是控件的行为，这里只关心它能不能
// 画出选中态；其余名字（包括空字符串）都落到 `"assist"`。
enum class Variant : int {
    Assist = 0,
    Filter = 1,
};

Variant variantOf(const ChipView& view) noexcept {
    return view.variant == "filter" ? Variant::Filter : Variant::Assist;
}

// 选中态只在筛选芯片上成立：assist 芯片在 MD3 里没有这个状态，因此模型里一个多余
// 的 `IsCheckedKey` 值不会凭空画出一个勾、也不会换掉容器令牌。
bool selected(const ChipView& view) noexcept {
    return view.checked && variantOf(view) == Variant::Filter;
}

// MD3 的芯片外观：一条 32 DIP 高的中等圆角容器，加可选的对勾与 `LabelLarge` 标签。
//
// 交互反馈不在这里重写：状态层、水波纹与焦点环由 `InteractionFeedback` 提供，与按钮
// 用的是同一份令牌数学（悬停 0.08 / 焦点 0.12 / 按下水波纹 0.12、450/105/375 ms、
// 焦点环脉冲曲线），因此同一状态下芯片与按钮的蒙版强度、动画时长与曲线完全一致。
class Md3ChipVisual final : public ChipVisual {
public:
    explicit Md3ChipVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const ChipView& view, Size available, std::optional<Size> content) override;
    Shape surface(const ChipView& view) const override;
    void stateChanged(const ChipView& view) override;
    void paint(PaintContext& context, const ChipView& view) override;
    void pressed(const ChipView& view, Point position) override;
    void released(const ChipView& view) override;

private:
    // 容器令牌：未选中是 `surface`，选中换 `secondary-container`；禁用压到 12%。
    Brush resolvedBackground(const ChipView& view) const;
    // 标签令牌：未选中 `on-surface`，选中 `on-secondary-container`；禁用压到 38%。
    Brush resolvedForeground(const ChipView& view) const;
    // 状态层颜色与标签同色，MD3 如此。
    Color stateLayerColor(const ChipView& view) const;
    // 未选中的 1 DIP `outline-variant` 轮廓；选中没有轮廓。
    BorderStyle tokenBorder(const ChipView& view) const;
    // 主题 `LabelLarge` 字号下的标签布局。
    TextLayout labelLayout(const ChipView& view, float width) const;
    // 对勾：16 DIP 见方盒子里的两段直线，`origin` 是盒子左上角。
    PathShape checkShape(Point origin) const;

    VisualHost& host_;
    InteractionFeedback feedback_;
};

Brush Md3ChipVisual::resolvedBackground(const ChipView& view) const {
    if (!view.enabled) {
        return SolidBrush{
            view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha)};
    }
    // 显式 `background()` 仍然优先：那是 `VisualHost` 的合并规则。
    const ColorRole role =
        selected(view) ? ColorRole::SecondaryContainer : ColorRole::Surface;
    return host_.resolveVisualBackground(view.theme.brush(role));
}

Brush Md3ChipVisual::resolvedForeground(const ChipView& view) const {
    if (!view.enabled) {
        return SolidBrush{
            view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha)};
    }
    const ColorRole role =
        selected(view) ? ColorRole::OnSecondaryContainer : ColorRole::OnSurface;
    return host_.resolveVisualForeground(view.theme.brush(role));
}

Color Md3ChipVisual::stateLayerColor(const ChipView& view) const {
    // MD3 要求状态层与标签同色：未选中 `on-surface`，选中 `on-secondary-container`。
    return view.theme.color(selected(view) ? ColorRole::OnSecondaryContainer
                                           : ColorRole::OnSurface);
}

BorderStyle Md3ChipVisual::tokenBorder(const ChipView& view) const {
    // 选中的筛选芯片没有轮廓：容器色本身就把它和表面分开了。
    if (selected(view)) {
        return BorderStyle{};
    }
    const Color color =
        view.enabled ? view.theme.color(ColorRole::OutlineVariant)
                     : view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha);
    BorderStyle outline;
    for (const BorderEdge edge :
         {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
        outline.edge(edge).width = kOutlineWidth;
        outline.edge(edge).brush = SolidBrush{color};
    }
    return outline;
}

TextLayout Md3ChipVisual::labelLayout(const ChipView& view, float width) const {
    const style::TypeStyle& label = view.theme.typography(style::TypeScale::LabelLarge);
    TextStyle style;
    style.font = host_.resolveVisualFont(label.font);
    style.lineHeight = label.lineHeight;
    style.letterSpacing = label.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.foreground = resolvedForeground(view);
    return TextLayout::create(view.text, style, width, view.dpiScale);
}

PathShape Md3ChipVisual::checkShape(Point origin) const {
    // 与复选框的对勾同一套画法（两段直线、圆头圆角），只是盒子更大、线更粗。
    return PathShape{.figures = {PathFigure{
                         .startPoint = Point{origin.x + 3.0f, origin.y + 8.5f},
                         .segments = {LineSegment{Point{origin.x + 6.5f, origin.y + 12.0f}},
                                      LineSegment{Point{origin.x + 13.0f, origin.y + 4.5f}}},
                         .isClosed = false,
                     }}};
}

Shape Md3ChipVisual::surface(const ChipView& view) const {
    // `corner-small`：MD3 芯片是 8 DIP，显式 `cornerRadius()` 仍然覆盖它。
    const float radius = view.theme.cornerRadius(style::ShapeScale::Small);
    return rectShape(view.bounds, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Size Md3ChipVisual::measure(const ChipView& view,
                            Size available,
                            std::optional<Size> content) {
    Size desired;
    if (content.has_value()) {
        // 内容子元素自带尺寸；芯片只保证自己的最小高度。
        desired = *content;
    } else {
        // 标签按 `LabelLarge` 问自己的宽度，只有被挤窄时才缩。
        const TextLayout natural = labelLayout(view, 0.0f);
        const float inset =
            2.0f * kHorizontalPadding + (selected(view) ? kCheckSize + kCheckGap : 0.0f);
        const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
        const float room = bounded > 0.0f ? (std::max)(bounded - inset, 0.0f) : natural.width();
        const float labelWidth = (std::min)(natural.width(), room);
        // MD3 的芯片容器固定 32 DIP：`LabelLarge` 的 20 DIP 行框居中放在里面，8 DIP 的
        // 上下留白是**最小留白**而不是加在行框上的内边距——无条件加会得到 36 DIP，与
        // MD3 的 32 不符。只有行框本身就超过 32 DIP（用户放大字体）时，上下各 8 DIP 才
        // 真正变成高度的一部分，容器跟着长高。
        const float height = natural.height() <= kMinHeight
                                 ? kMinHeight
                                 : natural.height() + 2.0f * kVerticalPadding;
        desired = Size{labelWidth + inset, height};
    }
    return Size{desired.width, (std::max)(desired.height, kMinHeight)};
}

void Md3ChipVisual::stateChanged(const ChipView& view) {
    // 勾选变化也会走到这里：对反馈来说悬停/按下/焦点没变，是一次幂等的空调用。
    feedback_.stateChanged(view.theme, view.hovered, view.pressed, view.focused);
}

void Md3ChipVisual::pressed(const ChipView& view, Point position) {
    (void)view;
    feedback_.pressed(position);
}

void Md3ChipVisual::released(const ChipView& view) {
    (void)view;
    feedback_.released();
}

void Md3ChipVisual::paint(PaintContext& context, const ChipView& view) {
    const Shape bounds = surface(view);
    const Brush container = resolvedBackground(view);
    if (!container.isNone()) {
        context.drawShape(bounds, container);
    }
    // 状态层与水波纹：与按钮共用同一份实现，画在容器之上、内容之下，并按容器轮廓裁剪。
    const Color overlay = stateLayerColor(view);
    feedback_.paintStateLayers(context, bounds, overlay);
    feedback_.paintRipple(context, bounds, view.bounds, overlay);
    // 未选中的 1 DIP `outline-variant` 轮廓；显式 `border()` 覆盖它。
    const BorderStyle border = host_.resolveVisualBorder(tokenBorder(view));
    if (!border.isEmpty()) {
        context.drawBorder(bounds, border);
    }
    // MD3 焦点环：禁用时不画——焦点可能还留在控件上（例如它刚被禁用），但禁用控件
    // 不应再显示键盘焦点指示。
    if (view.enabled) {
        feedback_.paintFocus(context, view.theme, bounds, kFocusRingOffset);
    }

    // 内容：选中时 [16 DIP 对勾][8 DIP 间距][标签]，整组在扣掉水平内边距的盒子里居中。
    // 对勾与标签的竖直位置都以容器为基准居中：32 DIP 的容器里行框上下各剩几个 DIP，
    // 靠 `kVerticalPadding` 记着的"最少 8 DIP"只在小字时成立，居中才是 MD3 的排版。
    const float innerX = view.bounds.x + kHorizontalPadding;
    const float innerWidth = (std::max)(view.bounds.width - 2.0f * kHorizontalPadding, 0.0f);
    const TextLayout label = labelLayout(view, innerWidth);
    const float inkWidth = (std::min)(labelLayout(view, 0.0f).width(), innerWidth);
    const float markWidth = selected(view) ? kCheckSize + kCheckGap : 0.0f;
    const float start = innerX + (innerWidth - (markWidth + inkWidth)) * 0.5f;
    const Brush foreground = resolvedForeground(view);
    if (selected(view)) {
        StrokeStyle stroke;
        stroke.width = kCheckWidth;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = foreground;
        const float checkY = view.bounds.y + (view.bounds.height - kCheckSize) * 0.5f;
        context.drawShape(checkShape(Point{start, checkY}), Brush::none(), stroke);
    }
    if (!view.text.empty()) {
        const Point origin{start + markWidth,
                           view.bounds.y + (view.bounds.height - label.height()) * 0.5f};
        context.drawText(label, origin, foreground);
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<ChipVisual> createChipVisual(VisualHost& host) {
    return std::make_unique<md3::Md3ChipVisual>(host);
}

} // namespace jewel::style
