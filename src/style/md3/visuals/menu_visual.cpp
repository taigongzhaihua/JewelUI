#include <jewel/style/control_visual.hpp>

#include <jewel/graphics/box_shape.hpp>
#include <jewel/style/color_role.hpp>

#include <algorithm>
#include <cmath>

#include "popup_shadow.hpp"

namespace jewel::style::md3 {
namespace {

// MD3 菜单容器的度量：`surface-container`、`corner-extra-small`、上下各 8 DIP 内边距；
// 横向留给菜单项自己的左右内边距，卡片只留 8 DIP，让高亮块不贴着圆角。
constexpr float kPaddingY = 8.0f;
constexpr float kPaddingX = 8.0f;
// 菜单宽度上下限：MD3 给的是 112..280 DIP。
constexpr float kMinWidth = 112.0f;
constexpr float kMaxWidth = 280.0f;

Rect cardBounds(const MenuView& view) {
    const float bleed = popupShadowBleed();
    return Rect{view.bounds.x + bleed,
                view.bounds.y + bleed,
                (std::max)(view.bounds.width - 2.0f * bleed, 0.0f),
                (std::max)(view.bounds.height - 2.0f * bleed, 0.0f)};
}

// 菜单容器的 MD3 外观：一块圆角卡片与两层柔和阴影。每一行是 `MenuItem` 子控件，由
// `MenuItemVisual` 绘制；容器不参与行内容排版。
class Md3MenuVisual final : public MenuVisual {
public:
    explicit Md3MenuVisual(VisualHost& host) : host_(host) {}

    float shadowBleed() const override { return popupShadowBleed(); }

    Thickness contentPadding() const override {
        return Thickness::symmetric(kPaddingX, kPaddingY);
    }

    Size measure(const MenuView& view, Size available) override {
        float cardWidth =
            (std::clamp)(view.contentSize.width + 2.0f * kPaddingX, kMinWidth, kMaxWidth);
        float cardHeight = view.contentSize.height + 2.0f * kPaddingY;
        const float bleed = popupShadowBleed();
        if (std::isfinite(available.width)) {
            cardWidth = (std::min)(cardWidth, (std::max)(available.width - 2.0f * bleed, 1.0f));
        }
        if (std::isfinite(available.height)) {
            // 高度：内容比可用高度还高时不硬撑——窗口会被工作区夹住，硬撑只会把行画到
            // 容器外面；看不见的行由菜单的滚动偏移带出来。
            cardHeight =
                (std::min)(cardHeight, (std::max)(available.height - 2.0f * bleed, 1.0f));
        }
        return Size{cardWidth + 2.0f * bleed, cardHeight + 2.0f * bleed};
    }

    Rect submenuAnchor(const MenuView& view, Rect row) override {
        if (!(row.height > 0.0f)) {
            return row;
        }
        // 下一级贴着卡片的右边，而不是贴着行：行比卡片内缩了一圈内边距，照行摆会让
        // 子菜单压进卡片里，看起来像浮层叠错了位置。
        const Rect card = cardBounds(view);
        return Rect{card.x + card.width, row.y, 0.0f, row.height};
    }

    void paint(PaintContext& context, const MenuView& view) override {
        const Rect card = cardBounds(view);
        if (!(card.width > 0.0f) || !(card.height > 0.0f)) {
            return;
        }
        const float radius = view.theme.cornerRadius(ShapeScale::ExtraSmall);
        const Shape surface =
            rectShape(card, host_.resolveVisualCorners(CornerRadii::uniform(radius)),
                      host_.resolveVisualSmoothing(CornerSmoothing{}));
        // 阴影压在容器下面，否则会把容器自己涂暗。浮层用包里那套两层的柔和阴影，
        // 不用高度档位（档位的模糊半径是移动端尺码，在 PC 上又小又硬）。
        paintPopupShadow(context, host_, view.theme, surface);
        context.drawShape(
            surface, host_.resolveVisualBackground(view.theme.brush(ColorRole::SurfaceContainer)));
    }

private:
    VisualHost& host_;
};

} // namespace
} // namespace jewel::style::md3

namespace jewel::style {

std::unique_ptr<MenuVisual> createMenuVisual(VisualHost& host) {
    return std::make_unique<md3::Md3MenuVisual>(host);
}

} // namespace jewel::style
