#include <jewel/style/control_visual.hpp>

#include <jewel/animation/animated_value.hpp>
#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/path_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <cmath>

namespace jewel::style::md3 {
namespace {

// MD3 数字输入框的步进列：宽 32 DIP、与文本框之间留 2 DIP 缝；整列与文本框同高
// （最小 40 DIP，与 TextBoxVisual 的 kMinHeight 一致）。圆角与文本框同为
// `corner-extra-small`（4 DIP），填充/描边的容器令牌也与文本框对齐。
constexpr float kGap = 2.0f;
constexpr float kSpinWidth = 32.0f;
constexpr float kMinHeight = 40.0f;
constexpr float kOutlineWidth = 1.0f;

// 状态层强度：md-sys-state 的 hover 8%、press 12%。
constexpr float kHoverAlpha = 0.08f;
constexpr float kPressAlpha = 0.12f;

// 禁用的内容不透明度（与文本框的 38% 一致）。
constexpr float kDisabledContentAlpha = 0.38f;

// 箭头折线：半宽 5、半高 3、2 DIP 圆头描边（一个朝上的 "V"）。
constexpr float kChevronHalfWidth = 4.5f;
constexpr float kChevronHalfHeight = 2.5f;
constexpr float kChevronStroke = 2.0f;

enum class Variant : int {
    Filled = 0,
    Outlined = 1,
};

Variant variantOf(const NumberBoxView& view) noexcept {
    return view.variant == "outlined" ? Variant::Outlined : Variant::Filled;
}

struct NumberBoxRects {
    Rect field;
    Rect column;
};

NumberBoxRects boxRects(const NumberBoxView& view) {
    const Rect& bounds = view.bounds;
    const float width = (std::max)(bounds.width, 0.0f);
    const float gap = width > kGap ? kGap : 0.0f;
    const float spinWidth = (std::min)(kSpinWidth, (std::max)(width - gap, 0.0f));
    const float fieldWidth = (std::max)(width - gap - spinWidth, 0.0f);
    return NumberBoxRects{
        Rect{bounds.x, bounds.y, fieldWidth, bounds.height},
        Rect{bounds.x + fieldWidth + gap, bounds.y, spinWidth, bounds.height},
    };
}

// 朝上（`up`）或朝下（`!up`）的折线箭头，中心落在按钮正中。
PathShape chevronShape(Point centre, bool up) {
    const float direction = up ? 1.0f : -1.0f;
    PathFigure figure;
    figure.startPoint = Point{centre.x - kChevronHalfWidth, centre.y + direction * kChevronHalfHeight};
    figure.segments = {LineSegment{Point{centre.x, centre.y - direction * kChevronHalfHeight}},
                       LineSegment{Point{centre.x + kChevronHalfWidth,
                                         centre.y + direction * kChevronHalfHeight}}};
    figure.isClosed = false;
    PathShape shape;
    shape.figures = {figure};
    return shape;
}

// MD3 数字输入框的步进列外观：一列两格的上下按钮，容器与文本框同一套样式名，
// 每格各有悬停/按下状态层，箭头是描边折线而不是字符。
class Md3NumberBoxVisual final : public NumberBoxVisual {
public:
    explicit Md3NumberBoxVisual(VisualHost& host)
        : host_(host),
          upHover_(host.createAnimatedValue(0.0f)),
          upPress_(host.createAnimatedValue(0.0f)),
          downHover_(host.createAnimatedValue(0.0f)),
          downPress_(host.createAnimatedValue(0.0f)) {}

    float trailingInset(const NumberBoxView& view) const override;
    Size measure(const NumberBoxView& view, Size available, Size field) override;
    Rect fieldBounds(const NumberBoxView& view) const override;
    int spinAt(const NumberBoxView& view, Point position) const override;
    void stateChanged(const NumberBoxView& view) override;
    void paint(PaintContext& context, const NumberBoxView& view) override;

private:
    void animateHalf(const NumberBoxView& view,
                     anim::AnimatedValue<float>& hover,
                     anim::AnimatedValue<float>& press,
                     bool& hoveredState,
                     bool& pressedState,
                     bool hovered,
                     bool pressed);
    Shape columnShape(const NumberBoxView& view, const Rect& column) const;
    Shape halfShape(const NumberBoxView& view, const Rect& column, bool top) const;
    Color contentColor(const NumberBoxView& view) const;

    VisualHost& host_;
    anim::AnimatedValue<float> upHover_;
    anim::AnimatedValue<float> upPress_;
    anim::AnimatedValue<float> downHover_;
    anim::AnimatedValue<float> downPress_;
    bool upHovered_ = false;
    bool upPressed_ = false;
    bool downHovered_ = false;
    bool downPressed_ = false;
};

float Md3NumberBoxVisual::trailingInset(const NumberBoxView& view) const {
    (void)view;
    return kGap + kSpinWidth;
}

Size Md3NumberBoxVisual::measure(const NumberBoxView& view, Size available, Size field) {
    const float width = field.width + trailingInset(view);
    const float bounded = std::isfinite(available.width) ? available.width : 0.0f;
    const float clampedWidth = bounded > 0.0f ? (std::min)(width, bounded) : width;
    return Size{clampedWidth, (std::max)(field.height, kMinHeight)};
}

Rect Md3NumberBoxVisual::fieldBounds(const NumberBoxView& view) const {
    return boxRects(view).field;
}

int Md3NumberBoxVisual::spinAt(const NumberBoxView& view, Point position) const {
    const Rect column = boxRects(view).column;
    if (column.width <= 0.0f || column.height <= 0.0f || !column.contains(position)) {
        return NumberBoxView::kNoSpin;
    }
    const float middle = column.y + column.height * 0.5f;
    // 半开区间：正好落在中线上的点归下半（减）。
    return position.y < middle ? NumberBoxView::kUpSpin : NumberBoxView::kDownSpin;
}

void Md3NumberBoxVisual::animateHalf(const NumberBoxView& view,
                                     anim::AnimatedValue<float>& hover,
                                     anim::AnimatedValue<float>& press,
                                     bool& hoveredState,
                                     bool& pressedState,
                                     bool hovered,
                                     bool pressed) {
    if (hovered == hoveredState && pressed == pressedState) {
        return;
    }
    hoveredState = hovered;
    pressedState = pressed;
    // 淡入用标准减速、淡出用标准加速（设计 08 §5.5）；时长随主题的动效缩放。
    const bool normal = !hovered && !pressed;
    const MotionToken token = normal ? MotionToken::StandardAccelerate
                                     : MotionToken::StandardDecelerate;
    const detail::AnimMotion animation = detail::motionOf(view.theme, token);
    host_.animateVisual(
        anim::tween(hover, hovered ? 1.0f : 0.0f, animation.duration, animation.easing));
    host_.animateVisual(
        anim::tween(press, pressed ? 1.0f : 0.0f, animation.duration, animation.easing));
}

void Md3NumberBoxVisual::stateChanged(const NumberBoxView& view) {
    const bool enabled = view.enabled;
    animateHalf(view, upHover_, upPress_, upHovered_, upPressed_,
                enabled && view.hoveredSpin == NumberBoxView::kUpSpin,
                enabled && view.pressedSpin == NumberBoxView::kUpSpin);
    animateHalf(view, downHover_, downPress_, downHovered_, downPressed_,
                enabled && view.hoveredSpin == NumberBoxView::kDownSpin,
                enabled && view.pressedSpin == NumberBoxView::kDownSpin);
}

Color Md3NumberBoxVisual::contentColor(const NumberBoxView& view) const {
    const Theme& theme = view.theme;
    if (!view.enabled) {
        return theme.color(ColorRole::OnSurface).withAlpha(kDisabledContentAlpha);
    }
    return theme.color(ColorRole::OnSurfaceVariant);
}

Shape Md3NumberBoxVisual::columnShape(const NumberBoxView& view, const Rect& column) const {
    const float radius = view.theme.cornerRadius(ShapeScale::ExtraSmall);
    return rectShape(column, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

Shape Md3NumberBoxVisual::halfShape(const NumberBoxView& view,
                                    const Rect& column,
                                    bool top) const {
    const float radius = view.theme.cornerRadius(ShapeScale::ExtraSmall);
    CornerRadii corners;
    const Rect rect = top ? Rect{column.x, column.y, column.width, column.height * 0.5f}
                          : Rect{column.x, column.y + column.height * 0.5f, column.width,
                                 column.height * 0.5f};
    if (top) {
        corners.topLeft = radius;
        corners.topRight = radius;
    } else {
        corners.bottomLeft = radius;
        corners.bottomRight = radius;
    }
    return rectShape(rect, host_.resolveVisualCorners(corners),
                     host_.resolveVisualSmoothing(CornerSmoothing{}));
}

void Md3NumberBoxVisual::paint(PaintContext& context, const NumberBoxView& view) {
    const Rect column = boxRects(view).column;
    if (column.width <= 0.0f || column.height <= 0.0f) {
        return;
    }
    const Theme& theme = view.theme;
    const Shape columnPath = columnShape(view, column);
    const Variant variant = variantOf(view);
    const Color content = contentColor(view);

    // 容器：填充式用与文本框相同的 `surface-container-highest`，描边式透明；禁用统一 4%。
    if (!view.enabled) {
        context.drawShape(columnPath,
                          SolidBrush{theme.color(ColorRole::OnSurface).withAlpha(0.04f)});
    } else if (variant == Variant::Filled) {
        context.drawShape(columnPath,
                          host_.resolveVisualBackground(
                              theme.brush(ColorRole::SurfaceContainerHighest)));
    }

    // 状态层按半格画：悬停 8%、按下 12% 取最大值，裁在自己那一半的圆角轮廓里。
    const auto drawLayer = [&context, &content](const Shape& half, float hover, float press) {
        const float alpha = (std::max)(kHoverAlpha * hover, kPressAlpha * press);
        if (alpha > 0.0f) {
            context.drawShape(half, SolidBrush{content.withAlpha(alpha)});
        }
    };
    const Shape topHalf = halfShape(view, column, true);
    const Shape bottomHalf = halfShape(view, column, false);
    drawLayer(topHalf, upHover_.get(), upPress_.get());
    drawLayer(bottomHalf, downHover_.get(), downPress_.get());

    // 轮廓（只有描边式有）：1 DIP，与文本框的描边同一枚 `outline` 令牌；禁用压到 12%。
    if (variant == Variant::Outlined) {
        BorderStyle border;
        const Color color =
            view.enabled ? theme.color(ColorRole::Outline)
                         : theme.color(ColorRole::OnSurface).withAlpha(0.12f);
        for (const BorderEdge edge :
             {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
            border.edge(edge).width = kOutlineWidth;
            border.edge(edge).brush = SolidBrush{color};
        }
        context.drawBorder(columnPath, border);
    }

    // 两格之间的分隔线：`outline-variant`，左右各留 6 DIP。
    const float middle = column.y + column.height * 0.5f;
    if (column.height >= 16.0f) {
        const Color dividerColor =
            view.enabled ? theme.color(ColorRole::OutlineVariant)
                         : theme.color(ColorRole::OnSurface).withAlpha(0.12f);
        context.drawShape(
            rectShape(Rect{column.x + 6.0f, middle - 0.5f, (std::max)(column.width - 12.0f, 0.0f),
                           1.0f},
                      CornerRadii{}, CornerSmoothing{}),
            SolidBrush{dividerColor});
    }

    // 两个箭头：描边折线，颜色与状态层同源；禁用 38%。
    StrokeStyle stroke;
    stroke.width = kChevronStroke;
    stroke.cap = LineCap::Round;
    stroke.join = LineJoin::Round;
    stroke.brush = SolidBrush{content};
    const float halfHeight = column.height * 0.5f;
    context.drawShape(chevronShape(Point{column.x + column.width * 0.5f, column.y + halfHeight * 0.5f},
                                   true),
                      Brush::none(), stroke);
    context.drawShape(chevronShape(Point{column.x + column.width * 0.5f, middle + halfHeight * 0.5f},
                                   false),
                      Brush::none(), stroke);
}

} // namespace

} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<NumberBoxVisual> createNumberBoxVisual(VisualHost& host) {
    return std::make_unique<md3::Md3NumberBoxVisual>(host);
}

} // namespace jewel::style
