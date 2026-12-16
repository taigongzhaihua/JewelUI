#include <jewel/style/control_visual.hpp>

#include <jewel/animation/tween.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/ui/control_paint.hpp>

#include <algorithm>
#include <cmath>

namespace jewel::style::md3 {
namespace {

// M3 Expressive 竖向菜单：容器内容内边距 2 DIP，行槽（48）与分隔槽（8）由菜单项视觉
// 自己留出 2 DIP 的内缩，因此选中/悬停形状与卡片边缘实际相距 4 DIP。
constexpr float kPadding = 2.0f;
// 菜单宽度上下限：MD3 给的是 112..280 DIP。
constexpr float kMinWidth = 112.0f;
constexpr float kMaxWidth = 280.0f;

// MD3 的 elevation 2：一层贴身接触阴影加一层小范围环境阴影。
constexpr float kContactBlur = 2.0f;
constexpr float kContactOffsetY = 1.0f;
constexpr float kContactAlpha = 0.12f;
constexpr float kAmbientBlur = 8.0f;
constexpr float kAmbientOffsetY = 2.0f;
constexpr float kAmbientAlpha = 0.14f;
constexpr float kShadowBleed = kAmbientBlur + kAmbientOffsetY;

Rect cardBounds(const MenuView& view) {
    return Rect{view.bounds.x + kShadowBleed,
                view.bounds.y + kShadowBleed,
                (std::max)(view.bounds.width - 2.0f * kShadowBleed, 0.0f),
                (std::max)(view.bounds.height - 2.0f * kShadowBleed, 0.0f)};
}

ShadowStyle shadowLayer(const Theme& theme, float blur, float offsetY, float alpha) {
    ShadowStyle style;
    style.color = theme.color(ColorRole::Shadow).withAlpha(alpha);
    style.blurRadius = blur;
    style.offset = Point{0.0f, offsetY};
    return style;
}

// 菜单容器的 MD3 外观：一块大圆角卡片与 elevation 2 阴影。每一行是 `MenuItem`
// 子控件，由 `MenuItemVisual` 绘制；容器不参与行内容排版。
class Md3MenuVisual final : public MenuVisual {
public:
    explicit Md3MenuVisual(VisualHost& host)
        : host_(host), activeProgress_(host.createAnimatedValue(1.0f)) {}

    float shadowBleed() const override { return kShadowBleed; }

    Thickness contentPadding() const override { return Thickness::all(kPadding); }

    void stateChanged(const MenuView& view) override {
        if (view.active == active_) {
            return;
        }
        active_ = view.active;
        const MotionToken token = view.active ? MotionToken::StandardDecelerate
                                              : MotionToken::StandardAccelerate;
        const detail::AnimMotion motion = detail::motionOf(view.theme, token);
        host_.animateVisual(anim::tween(activeProgress_, view.active ? 1.0f : 0.0f,
                                        motion.duration, motion.easing));
    }

    Size measure(const MenuView& view, Size available) override {
        float cardWidth =
            (std::clamp)(view.contentSize.width + 2.0f * kPadding, kMinWidth, kMaxWidth);
        float cardHeight = view.contentSize.height + 2.0f * kPadding;
        if (std::isfinite(available.width)) {
            cardWidth =
                (std::min)(cardWidth, (std::max)(available.width - 2.0f * kShadowBleed, 1.0f));
        }
        if (std::isfinite(available.height)) {
            // 高度：内容比可用高度还高时不硬撑——窗口会被工作区夹住，硬撑只会把行画到
            // 容器外面；看不见的行由菜单的滚动偏移带出来。
            cardHeight =
                (std::min)(cardHeight, (std::max)(available.height - 2.0f * kShadowBleed, 1.0f));
        }
        return Size{cardWidth + 2.0f * kShadowBleed, cardHeight + 2.0f * kShadowBleed};
    }

    Rect submenuAnchor(const MenuView& view, Rect row) override {
        if (!(row.height > 0.0f)) {
            return row;
        }
        // 下一级贴着卡片的右边，而不是贴着行槽：行槽比卡片内缩了一圈内边距，照行槽摆
        // 会让子菜单压进卡片里，看起来像浮层叠错了位置。
        const Rect card = cardBounds(view);
        return Rect{card.x + card.width, row.y, 0.0f, row.height};
    }

    void paint(PaintContext& context, const MenuView& view) override {
        const Rect card = cardBounds(view);
        if (!(card.width > 0.0f) || !(card.height > 0.0f)) {
            return;
        }
        // 活跃菜单是 16 DIP 大圆角；打开子菜单后父菜单平滑回落到 12 DIP，用形状变化标出
        // 当前键盘焦点在哪一层。Gap 把菜单切组后，只有整列首组的上外角与末组的下外角
        // 保留可变的大圆角；朝向间隙的组边缘用次级圆角（12 DIP），与行形状仍保持 4 DIP
        // 同心差。8 DIP 的 Small 圆角在 1x DPI 下弧高不足 3 像素，视觉上会退化成直切角。
        const float inactiveRadius = view.theme.cornerRadius(ShapeScale::Medium);
        const float activeRadius = view.theme.cornerRadius(ShapeScale::Large);
        const float progress = std::clamp(activeProgress_.get(), 0.0f, 1.0f);
        const float outerRadius = inactiveRadius + (activeRadius - inactiveRadius) * progress;
        const float gapRadius = inactiveRadius;
        const auto cornersFor = [outerRadius, gapRadius](std::size_t index, std::size_t count) {
            if (count <= 1) {
                return CornerRadii::uniform(outerRadius);
            }
            CornerRadii corners = CornerRadii::uniform(gapRadius);
            if (index == 0) {
                corners.topLeft = outerRadius;
                corners.topRight = outerRadius;
            }
            if (index + 1 == count) {
                corners.bottomLeft = outerRadius;
                corners.bottomRight = outerRadius;
            }
            return corners;
        };
        const auto surfaceFor = [this](const Rect& rect, const CornerRadii& corners) {
            return rectShape(rect, host_.resolveVisualCorners(corners),
                             host_.resolveVisualSmoothing(CornerSmoothing{}));
        };
        const auto paintShadows = [this, &context, &view](const Shape& surface) {
            for (const ShadowStyle& token :
                 {shadowLayer(view.theme, kAmbientBlur, kAmbientOffsetY, kAmbientAlpha),
                  shadowLayer(view.theme, kContactBlur, kContactOffsetY, kContactAlpha)}) {
                const ShadowStyle shadow = host_.resolveVisualShadow(token);
                if (!shadow.isEmpty()) {
                    context.drawShadow(surface, shadow);
                }
            }
        };
        const Brush background =
            host_.resolveVisualBackground(view.theme.brush(ColorRole::SurfaceContainerLow));
        if (view.groups.empty()) {
            const Shape surface = surfaceFor(card, CornerRadii::uniform(outerRadius));
            paintShadows(surface);
            context.drawShape(surface, background);
            return;
        }
        // 分组间隙变体：每组是一张独立卡片。先把所有阴影画完再铺表面，后一组的阴影
        // 才不会压到前一组卡片上。
        for (std::size_t index = 0; index < view.groups.size(); ++index) {
            const Rect& group = view.groups[index];
            if (group.width > 0.0f && group.height > 0.0f) {
                paintShadows(surfaceFor(group, cornersFor(index, view.groups.size())));
            }
        }
        for (std::size_t index = 0; index < view.groups.size(); ++index) {
            const Rect& group = view.groups[index];
            if (group.width > 0.0f && group.height > 0.0f) {
                context.drawShape(surfaceFor(group, cornersFor(index, view.groups.size())),
                                  background);
            }
        }
    }

private:
    VisualHost& host_;
    // 活跃层进度：1 = 完整大圆角（16 DIP），0 = 子菜单展开后回落的次级圆角（12 DIP）。
    anim::AnimatedValue<float> activeProgress_;
    bool active_ = true;
};

} // namespace
} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<MenuVisual> createMenuVisual(VisualHost& host) {
    return std::make_unique<md3::Md3MenuVisual>(host);
}

} // namespace jewel::style
