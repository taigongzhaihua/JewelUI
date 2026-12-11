#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

#include "check_mark.hpp"
#include "focus_ring.hpp"
#include "interaction_feedback.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 分段按钮几何（`md.comp.segmented-button`）：容器 40 DIP 高、每段水平内边距 12 DIP；
// 段之间与四周都是 1 DIP `outline`；两端是 `corner-full`（高度的一半，20 DIP），内部
// 共享边是直角——所以两端看起来是圆头、中间是拼接的方块。
constexpr float kHorizontalPadding = 12.0f;
constexpr float kVerticalPadding = 8.0f;
constexpr float kMinHeight = 40.0f;

// 选中段在标签前画一个 16 DIP 的对勾，再留 8 DIP 间距（与芯片同一组常量）。
constexpr float kCheckSize = 16.0f;
constexpr float kCheckGap = 8.0f;
constexpr float kCheckWidth = 2.0f;

// 轮廓宽度：MD3 `outline-width` 是 1 DIP。
constexpr float kOutlineWidth = 1.0f;

// 焦点环外扩与按钮/芯片同值（规格 2 DIP，取 3.5 让带宽的两条边落在整设备像素上）。
constexpr float kFocusRingOffset = 3.5f;

// MD3 禁用态：容器 `on-surface` 12%、标签与对勾 38%，与按钮、芯片同一组 alpha。
constexpr float kDisabledContainerAlpha = 0.12f;
constexpr float kDisabledContentAlpha = 0.38f;

// MD3 的分段按钮外观：逐段容器 + 共享边框 + 选中段的对勾 + `LabelLarge` 标签。
//
// 交互反馈不在这里重写：状态层、水波纹与焦点环由 `InteractionFeedback` 提供，与按钮、
// 芯片用的是同一份令牌数学（悬停 0.08 / 焦点 0.12 / 按下水波纹 0.12、450/105/375 ms、
// 焦点环脉冲曲线），因此同一状态下三者的蒙版强度、动画时长与曲线完全一致。
class Md3SegmentedButtonVisual final : public SegmentedButtonVisual {
public:
    explicit Md3SegmentedButtonVisual(VisualHost& host) : host_(host), feedback_(host) {}

    Size measure(const SegmentedButtonView& view, Size available) override;
    Shape surface(const SegmentedButtonView& view) const override;
    void stateChanged(const SegmentedButtonView& view) override;
    void paint(PaintContext& context, const SegmentedButtonView& view) override;
    void pressed(const SegmentedButtonView& view, Point position) override;
    void released(const SegmentedButtonView& view) override;
    int segmentAt(const SegmentedButtonView& view, Point position) const override;

private:
    // 这一段是否选中。
    bool selected(const SegmentedButtonView& view, std::size_t index) const noexcept;
    // 选中段给对勾与间距让出的宽度；其余段是 0。
    float checkWidth(const SegmentedButtonView& view, std::size_t index) const noexcept;
    // 主题 `LabelLarge` 字号下的标签布局，`width` 为 0 表示不限制。
    TextLayout labelLayout(const SegmentedButtonView& view, std::size_t index, float width) const;
    // 各段在控件本地坐标下的矩形，按排列宽度分配差量。
    std::vector<Rect> segmentRects(const SegmentedButtonView& view) const;
    // 单段的容器形状：只有最外两段的外侧两角是圆的。
    Shape segmentShape(const SegmentedButtonView& view, const Rect& rect, std::size_t index,
                       std::size_t count) const;
    // 容器令牌：未选中 `surface`，选中 `secondary-container`；禁用压到 12%。
    Brush resolvedBackground(const SegmentedButtonView& view, std::size_t index) const;
    // 标签令牌：未选中 `on-surface`，选中 `on-secondary-container`；禁用压到 38%。
    Brush resolvedForeground(const SegmentedButtonView& view, std::size_t index) const;
    // 状态层颜色与标签同色，MD3 如此。
    Color stateLayerColor(const SegmentedButtonView& view, std::size_t index) const;
    // 1 DIP `outline`：上下每段都画，左边只有第一段、右边每段都画（见实现里的说明）。
    BorderStyle tokenBorder(const SegmentedButtonView& view, std::size_t index) const;
    // 段内容：选中时 [16 DIP 对勾][8 DIP 间距][标签]，整组在扣掉内边距的盒子里居中。
    void paintContent(PaintContext& context,
                      const SegmentedButtonView& view,
                      const Rect& rect,
                      std::size_t index) const;

    VisualHost& host_;
    InteractionFeedback feedback_;
    // 最后悬停过的那一段：指针离开后蒙版要在原处淡出，而不是瞬间消失或跳到别的段。
    int lastHovered_ = -1;
    // 水波纹落在哪一段：与 `pressedIndex` 分开记，松开后（甚至同一帧里按下又松开）波纹
    // 还要在原处走完淡出，不能让 `pressedIndex` 回到 -1 时把它一起带走。
    int rippleIndex_ = -1;
};

bool Md3SegmentedButtonVisual::selected(const SegmentedButtonView& view,
                                        std::size_t index) const noexcept {
    return static_cast<int>(index) == view.selectedIndex;
}

float Md3SegmentedButtonVisual::checkWidth(const SegmentedButtonView& view,
                                           std::size_t index) const noexcept {
    // 禁用时对勾仍然画（只是压到 38%），因此给它的宽度不随 `enabled` 变。
    return selected(view, index) ? kCheckSize + kCheckGap : 0.0f;
}

TextLayout Md3SegmentedButtonVisual::labelLayout(const SegmentedButtonView& view,
                                                 std::size_t index,
                                                 float width) const {
    const style::TypeStyle& label = view.theme.typography(style::TypeScale::LabelLarge);
    TextStyle style;
    style.font = host_.resolveVisualFont(label.font);
    style.lineHeight = label.lineHeight;
    style.letterSpacing = label.letterSpacing;
    style.wrapping = TextWrapping::NoWrap;
    style.foreground = resolvedForeground(view, index);
    return TextLayout::create(view.items[index], style, width, view.dpiScale);
}

std::vector<Rect> Md3SegmentedButtonVisual::segmentRects(const SegmentedButtonView& view) const {
    const std::size_t count = view.items.size();
    std::vector<Rect> rects;
    if (count == 0) {
        return rects;
    }
    std::vector<float> ink(count, 0.0f);
    std::vector<float> widths(count, 0.0f);
    float total = 0.0f;
    for (std::size_t index = 0; index < count; ++index) {
        ink[index] = labelLayout(view, index, 0.0f).width();
        widths[index] = 2.0f * kHorizontalPadding + ink[index] + checkWidth(view, index);
        total += widths[index];
    }
    // 排列宽度与内容宽度不一致时按差量分配：宽了就把多出来的平均分给各段（控件被槽位
    // 拉宽时仍然铺满），窄了先压标签墨迹、留白与对勾不动；连留白都放不下才整体等比。
    const float target = view.bounds.width;
    if (target > 0.0f && std::abs(target - total) > 0.01f) {
        if (target > total) {
            const float extra = (target - total) / static_cast<float>(count);
            for (float& width : widths) {
                width += extra;
            }
        } else {
            float shrinkable = 0.0f;
            for (const float value : ink) {
                shrinkable += value;
            }
            if (shrinkable > 0.0f) {
                const float keep = (std::max)(1.0f - (total - target) / shrinkable, 0.0f);
                for (std::size_t index = 0; index < count; ++index) {
                    widths[index] = 2.0f * kHorizontalPadding + checkWidth(view, index) +
                                    ink[index] * keep;
                }
            }
            float fitted = 0.0f;
            for (const float width : widths) {
                fitted += width;
            }
            if (fitted > target && fitted > 0.0f) {
                const float scale = target / fitted;
                for (float& width : widths) {
                    width *= scale;
                }
            }
        }
    }
    rects.reserve(count);
    float x = view.bounds.x;
    for (std::size_t index = 0; index < count; ++index) {
        const float width = (std::max)(widths[index], 0.0f);
        rects.push_back(Rect{x, view.bounds.y, width, view.bounds.height});
        x += width;
    }
    return rects;
}

Shape Md3SegmentedButtonVisual::segmentShape(const SegmentedButtonView& view,
                                             const Rect& rect,
                                             std::size_t index,
                                             std::size_t count) const {
    // `corner-full` 是"短边的一半"这个比例，因此圆角半径跟着段高（通常 40 DIP → 20 DIP）。
    const float outer = view.theme.cornerRadius(style::ShapeScale::Full,
                                                (std::min)(rect.width, view.bounds.height));
    CornerRadii corners;
    if (index == 0) {
        corners.topLeft = outer;
        corners.bottomLeft = outer;
    }
    if (index + 1 == count) {
        corners.topRight = outer;
        corners.bottomRight = outer;
    }
    return rectShape(rect, host_.resolveVisualCorners(corners),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Shape Md3SegmentedButtonVisual::surface(const SegmentedButtonView& view) const {
    // 命中与焦点环沿整条轮廓走：两端圆、中间是直角段拼起来的直边。
    const float outer = view.theme.cornerRadius(style::ShapeScale::Full, view.bounds.height);
    return rectShape(view.bounds, host_.resolveVisualCorners(CornerRadii::uniform(outer)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Brush Md3SegmentedButtonVisual::resolvedBackground(const SegmentedButtonView& view,
                                                   std::size_t index) const {
    if (!view.enabled) {
        // 禁用时选中与未选中是同一块 12% 中性容器：选中的信息只剩标签与对勾的淡化。
        return SolidBrush{
            view.theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha)};
    }
    const ColorRole role =
        selected(view, index) ? ColorRole::SecondaryContainer : ColorRole::Surface;
    return host_.resolveVisualBackground(view.theme.brush(role));
}

Brush Md3SegmentedButtonVisual::resolvedForeground(const SegmentedButtonView& view,
                                                   std::size_t index) const {
    if (!view.enabled) {
        return SolidBrush{
            view.theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledContentAlpha)};
    }
    const ColorRole role =
        selected(view, index) ? ColorRole::OnSecondaryContainer : ColorRole::OnSurface;
    return host_.resolveVisualForeground(view.theme.brush(role));
}

Color Md3SegmentedButtonVisual::stateLayerColor(const SegmentedButtonView& view,
                                                std::size_t index) const {
    // MD3 要求状态层与标签同色：未选中 `on-surface`，选中 `on-secondary-container`。
    return view.theme.color(selected(view, index) ? ColorRole::OnSecondaryContainer
                                                  : ColorRole::OnSurface);
}

BorderStyle Md3SegmentedButtonVisual::tokenBorder(const SegmentedButtonView& view,
                                                  std::size_t index) const {
    const Color color =
        view.enabled ? view.theme.color(style::ColorRole::Outline)
                     : view.theme.color(style::ColorRole::OnSurface).withAlpha(kDisabledContainerAlpha);
    BorderStyle border;
    for (const BorderEdge edge :
         {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
        border.edge(edge).width = kOutlineWidth;
        border.edge(edge).brush = SolidBrush{color};
    }
    // 每段只画一条内部共享边：由**左边那一段的右边**画一次。两边各画 1 DIP 会得到
    // 2 DIP 的分隔线，正好把"段之间只有一条 1 DIP 细线"这件事画错。右边每段都画
    // （前 n-1 段是分隔线，最后一段是外沿），左边只有第一段画。
    if (index != 0) {
        border.left.width = 0.0f;
    }
    return border;
}

Size Md3SegmentedButtonVisual::measure(const SegmentedButtonView& view, Size available) {
    if (view.items.empty()) {
        return Size{};
    }
    float total = 0.0f;
    float height = kMinHeight;
    for (std::size_t index = 0; index < view.items.size(); ++index) {
        // 不给宽度：量出来的是标签自己的墨迹宽度，挤窄是排列阶段的事。
        const TextLayout natural = labelLayout(view, index, 0.0f);
        total += 2.0f * kHorizontalPadding + natural.width() + checkWidth(view, index);
        // MD3 的容器固定 40 DIP：行框高过 40 DIP（放大字体）时容器才跟着长高，上下各
        // 8 DIP 于是真正成为内边距。
        height = (std::max)(height, natural.height() + 2.0f * kVerticalPadding);
    }
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    if (bounded > 0.0f && total > bounded) {
        // 放不下就先按可用宽度报：排列阶段再按实际宽度压标签。
        total = bounded;
    }
    return Size{total, height};
}

void Md3SegmentedButtonVisual::stateChanged(const SegmentedButtonView& view) {
    if (view.hoveredIndex >= 0) {
        lastHovered_ = view.hoveredIndex;
    }
    // 悬停/按下取"是否有某一段"，焦点取整条控件：三组各自独立，共用实现按差异起过渡。
    feedback_.stateChanged(view.theme, view.hoveredIndex >= 0, view.pressedIndex >= 0,
                           view.focused);
}

void Md3SegmentedButtonVisual::pressed(const SegmentedButtonView& view, Point position) {
    // 水波纹只属于被按下的那一段：记下它，之后 `pressedIndex` 变了也照样画在原来的段上。
    rippleIndex_ = view.pressedIndex >= 0 ? view.pressedIndex : segmentAt(view, position);
    feedback_.pressed(position);
}

void Md3SegmentedButtonVisual::released(const SegmentedButtonView& view) {
    (void)view;
    feedback_.released();
}

int Md3SegmentedButtonVisual::segmentAt(const SegmentedButtonView& view,
                                        Point position) const {
    if (view.items.empty() || !view.bounds.contains(position)) {
        return -1;
    }
    const std::vector<Rect> rects = segmentRects(view);
    for (std::size_t index = 0; index < rects.size(); ++index) {
        // 半开区间：正好落在分隔线上的点归右边那一段，与画出来的边框一致。
        if (position.x < rects[index].x + rects[index].width) {
            return static_cast<int>(index);
        }
    }
    return static_cast<int>(rects.size()) - 1;
}

void Md3SegmentedButtonVisual::paintContent(PaintContext& context,
                                            const SegmentedButtonView& view,
                                            const Rect& rect,
                                            std::size_t index) const {
    const float innerWidth = (std::max)(rect.width - 2.0f * kHorizontalPadding, 0.0f);
    const float mark = checkWidth(view, index);
    const float room = (std::max)(innerWidth - mark, 0.0f);
    const float ink = (std::min)(labelLayout(view, index, 0.0f).width(), room);
    const float start = rect.x + kHorizontalPadding + (innerWidth - (mark + ink)) * 0.5f;
    const Brush foreground = resolvedForeground(view, index);
    if (selected(view, index) && innerWidth >= kCheckSize) {
        StrokeStyle stroke;
        stroke.width = kCheckWidth;
        stroke.cap = LineCap::Round;
        stroke.join = LineJoin::Round;
        stroke.brush = foreground;
        const float markY = rect.y + (rect.height - kCheckSize) * 0.5f;
        context.drawShape(checkMarkPath(Point{start, markY}, kCheckSize), Brush::none(), stroke);
    }
    if (room > 0.0f && !view.items[index].empty()) {
        // 排版宽度用剩下那块：`TextLayout` 拿到 0 表示"不限制"，会把字排出段外。
        const TextLayout label = labelLayout(view, index, room);
        const Point origin{start + mark, rect.y + (rect.height - label.height()) * 0.5f};
        context.drawText(label, origin, foreground);
    }
}

void Md3SegmentedButtonVisual::paint(PaintContext& context, const SegmentedButtonView& view) {
    const std::vector<Rect> rects = segmentRects(view);
    const std::size_t count = rects.size();
    if (count == 0) {
        return;
    }
    // 状态层落在指针所在的那一段；指针刚离开时按悬停进度在原处淡出。
    const int layer = view.hoveredIndex >= 0 ? view.hoveredIndex : lastHovered_;
    for (std::size_t index = 0; index < count; ++index) {
        const Rect& rect = rects[index];
        const Shape shape = segmentShape(view, rect, index, count);
        const Brush container = resolvedBackground(view, index);
        if (!container.isNone()) {
            context.drawShape(shape, container);
        }
        // 与按钮、芯片同一份状态层：只换"画在哪一段、用什么颜色"。
        if (static_cast<int>(index) == layer && feedback_.hoverProgress() > 0.0f) {
            feedback_.paintStateLayers(context, shape, stateLayerColor(view, index));
        }
        // 水波纹同样只属于被按下的那一段，按段自己的轮廓裁剪；按下点由 `pressed()` 记下，
        // 松开后仍在这一段走完淡出（与按钮、芯片的时序完全一致）。
        if (static_cast<int>(index) == rippleIndex_) {
            feedback_.paintRipple(context, shape, rect, stateLayerColor(view, index));
        }
        const BorderStyle border = host_.resolveVisualBorder(tokenBorder(view, index));
        if (!border.isEmpty()) {
            context.drawBorder(shape, border);
        }
        paintContent(context, view, rect, index);
    }
    // 焦点环沿整条控件：只有一个焦点停靠点，环就不该按段断开。禁用时不画——焦点可能
    // 还留在控件上（例如它刚被禁用），但禁用控件不应再显示键盘焦点指示。
    if (view.enabled) {
        feedback_.paintFocus(context, view.theme, surface(view), kFocusRingOffset);
    }
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<SegmentedButtonVisual> createSegmentedButtonVisual(VisualHost& host) {
    return std::make_unique<md3::Md3SegmentedButtonVisual>(host);
}

} // namespace jewel::style
