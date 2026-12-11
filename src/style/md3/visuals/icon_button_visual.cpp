#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <optional>
#include <string_view>

#include "focus_ring.hpp"
#include "interaction_feedback.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 图标按钮几何（`md.comp.icon-button`）：容器 40 DIP 见方、图标 24 DIP、四周 8 DIP
// 内边距。内边距是**最小**留白：图标更大时容器跟着长大，不把图标裁掉。
constexpr float kMinContainerSize = 40.0f;
constexpr float kInset = 8.0f;

// 轮廓宽度：MD3 `outline-width` 是 1 DIP。
constexpr float kOutlineWidth = 1.0f;

// 焦点环外扩与按钮、芯片同值（规格 2 DIP，取 3.5 让带宽的两条边落在整设备像素上）。
constexpr float kFocusRingOffset = 3.5f;

// MD3 禁用态：容器与轮廓 `on-surface` 12%、图标 38%，与按钮同一组 alpha。
constexpr float kDisabledContainerAlpha = 0.12f;
constexpr float kDisabledContentAlpha = 0.38f;

// MD3 的四个图标按钮样式名，由本包解释；框架不认识它们。
enum class Variant : int {
    Standard = 0,
    Filled = 1,
    Tonal = 2,
    Outlined = 3,
};

Variant variantOf(const IconButtonView& view) noexcept {
    if (view.variant == "filled") {
        return Variant::Filled;
    }
    if (view.variant == "tonal") {
        return Variant::Tonal;
    }
    if (view.variant == "outlined") {
        return Variant::Outlined;
    }
    // "standard"、空字符串与不认识的名字都落到默认样式。
    return Variant::Standard;
}

// 形状名与样式名是两条独立的轴：`shape("square")` 只把圆角从 20 DIP 收到 12 DIP。
bool squareShape(const IconButtonView& view) noexcept { return view.shape == "square"; }

// MD3 的图标按钮外观：一个 40 DIP 的圆形容器 + 可选轮廓，图标是挂载的子元素。
//
// 交互反馈不在这里重写：状态层、水波纹与焦点环由 `InteractionFeedback` 提供，与按钮、
// 芯片用的是同一份令牌数学（悬停 0.08 / 焦点 0.12 / 按下水波纹 0.12、450/105/375 ms、
// 焦点环脉冲曲线），因此同一状态下三者的蒙版强度、动画时长与曲线完全一致。
class Md3IconButtonVisual final : public IconButtonVisual {
public:
    explicit Md3IconButtonVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const IconButtonView& view,
                 Size available,
                 std::optional<Size> content) override;
    Shape surface(const IconButtonView& view) const override;
    void stateChanged(const IconButtonView& view) override;
    void paint(PaintContext& context, const IconButtonView& view) override;
    void pressed(const IconButtonView& view, Point position) override;
    void released(const IconButtonView& view) override;
    Color iconColor(const IconButtonView& view) const override;

private:
    // 容器令牌：standard/outlined 未选中透明；filled/tonal 与选中态各一套角色。
    Brush resolvedBackground(const IconButtonView& view) const;
    // 图标令牌：禁用压到 38%，其余按样式名与勾选取角色。
    Color resolvedIconColor(const IconButtonView& view) const;
    // 1 DIP `outline` 轮廓：只有 outlined 有；选中时去掉，禁用压到 12%。
    BorderStyle tokenBorder(const IconButtonView& view) const;

    VisualHost& host_;
    InteractionFeedback feedback_;
};

Brush Md3IconButtonVisual::resolvedBackground(const IconButtonView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        // standard/outlined 本来就没有容器；filled/tonal 是 `on-surface` 的 12%。
        if (variantOf(view) == Variant::Standard || variantOf(view) == Variant::Outlined) {
            return Brush::none();
        }
        return SolidBrush{
            theme.color(ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha)};
    }
    switch (variantOf(view)) {
    case Variant::Standard:
        // 选中态换成 MD3 的 `secondary-container`，未选中容器透明。
        return view.checked
                   ? host_.resolveVisualBackground(
                         theme.brush(ColorRole::SecondaryContainer))
                   : Brush::none();
    case Variant::Filled:
        return host_.resolveVisualBackground(theme.brush(ColorRole::Primary));
    case Variant::Tonal:
        return host_.resolveVisualBackground(theme.brush(ColorRole::SecondaryContainer));
    case Variant::Outlined:
        // 选中同样换成 `secondary-container`：MD3 的选中图标按钮不再保留轮廓。
        return view.checked
                   ? host_.resolveVisualBackground(
                         theme.brush(ColorRole::SecondaryContainer))
                   : Brush::none();
    }
    return Brush::none();
}

Color Md3IconButtonVisual::resolvedIconColor(const IconButtonView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha);
    }
    switch (variantOf(view)) {
    case Variant::Standard:
    case Variant::Outlined:
        // 未选中是 `on-surface-variant`；选中换成选中按钮的 `on-secondary-container`。
        return theme.color(view.checked ? ColorRole::OnSecondaryContainer
                                        : ColorRole::OnSurfaceVariant);
    case Variant::Filled:
        // filled 只有一套容器：选中与未选中都是 `on-primary`。
        return theme.color(ColorRole::OnPrimary);
    case Variant::Tonal:
        // tonal 同理：`secondary-container` 之上的 `on-secondary-container`。
        return theme.color(ColorRole::OnSecondaryContainer);
    }
    return theme.color(ColorRole::OnSurfaceVariant);
}

Color Md3IconButtonVisual::iconColor(const IconButtonView& view) const {
    const Color token = resolvedIconColor(view);
    // 显式 `foreground()` 仍然优先；渐变之类给不出单色的覆盖退回令牌色。
    if (const std::optional<Color> flat =
            host_.resolveVisualForeground(SolidBrush{token}).flatColor()) {
        return *flat;
    }
    return token;
}

BorderStyle Md3IconButtonVisual::tokenBorder(const IconButtonView& view) const {
    if (variantOf(view) != Variant::Outlined) {
        return BorderStyle{};
    }
    // 选中时没有轮廓：容器色本身就把它和表面分开了（与芯片、分段按钮同一条取舍）。
    // 禁用时保留 1 DIP 轮廓，颜色压到 `on-surface` 12%——禁用控件仍然要看出边界。
    if (view.enabled && view.checked) {
        return BorderStyle{};
    }
    const Color color =
        view.enabled ? view.theme.color(ColorRole::Outline)
                     : view.theme.color(ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha);
    BorderStyle outline;
    for (const BorderEdge edge :
         {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
        outline.edge(edge).width = kOutlineWidth;
        outline.edge(edge).brush = SolidBrush{color};
    }
    return outline;
}

Shape Md3IconButtonVisual::surface(const IconButtonView& view) const {
    // `corner-full`：40 DIP 的方形容器解析为 20 DIP 圆角。形状名 `"square"` 换成
    // `corner-medium`（12 DIP），容器尺寸不变。
    const Rect bounds = view.bounds;
    const float radius =
        squareShape(view)
            ? view.theme.cornerRadius(ShapeScale::Medium)
            : view.theme.cornerRadius(ShapeScale::Full,
                                      (std::min)(bounds.width, bounds.height));
    return rectShape(bounds, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Size Md3IconButtonVisual::measure(const IconButtonView& view,
                                  Size available,
                                  std::optional<Size> content) {
    (void)view;
    (void)available;
    // 图标自带尺寸；控件只保证 40 DIP 见方并加回四周 8 DIP 内边距。图标更大时容器长大。
    const Size icon = content.value_or(Size{});
    return Size{(std::max)(icon.width + 2.0f * kInset, kMinContainerSize),
                (std::max)(icon.height + 2.0f * kInset, kMinContainerSize)};
}

void Md3IconButtonVisual::stateChanged(const IconButtonView& view) {
    // 勾选变化也会走到这里：对反馈来说悬停/按下/焦点没变，是一次幂等的空调用。
    feedback_.stateChanged(view.theme, view.hovered, view.pressed, view.focused);
}

void Md3IconButtonVisual::pressed(const IconButtonView& view, Point position) {
    (void)view;
    feedback_.pressed(position);
}

void Md3IconButtonVisual::released(const IconButtonView& view) {
    (void)view;
    feedback_.released();
}

void Md3IconButtonVisual::paint(PaintContext& context, const IconButtonView& view) {
    const Shape bounds = surface(view);
    const Brush container = resolvedBackground(view);
    if (!container.isNone()) {
        context.drawShape(bounds, container);
    }
    // 状态层与水波纹：与按钮、芯片共用同一份实现，画在容器之上、图标之下，并按容器轮廓
    // 裁剪。状态层用图标色（MD3 如此），显式 `foreground()` 也会跟着走。
    const Color overlay = iconColor(view);
    feedback_.paintStateLayers(context, bounds, overlay);
    feedback_.paintRipple(context, bounds, view.bounds, overlay);
    // outlined 的 1 DIP `outline` 轮廓；显式 `border()` 覆盖它。
    const BorderStyle border = host_.resolveVisualBorder(tokenBorder(view));
    if (!border.isEmpty()) {
        context.drawBorder(bounds, border);
    }
    // MD3 焦点环：禁用时不画——焦点可能还留在控件上（例如它刚被禁用），但禁用控件
    // 不应再显示键盘焦点指示。
    if (view.enabled) {
        feedback_.paintFocus(context, view.theme, bounds, kFocusRingOffset);
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<IconButtonVisual> createIconButtonVisual(VisualHost& host) {
    return std::make_unique<md3::Md3IconButtonVisual>(host);
}

} // namespace jewel::style
