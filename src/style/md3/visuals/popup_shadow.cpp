#include "popup_shadow.hpp"

#include <algorithm>

namespace jewel::style::md3 {
namespace {

// 接触层：贴身、微微下移，负责"卡片离表面有多高"。模糊半径小、强度也小，只把卡片边
// 那一圈压实。
constexpr float kContactBlur = 6.0f;
constexpr float kContactOffsetY = 2.0f;
constexpr float kContactAlpha = 0.10f;

// 环境层：模糊半径大、下移得多，负责让边界化开。两层叠起来的效果是"贴身处深、远处淡"，
// 单层做不到——单层要么近处不够深（一层灰雾），要么远处不够淡（一圈硬边）。
constexpr float kAmbientBlur = 28.0f;
constexpr float kAmbientOffsetY = 10.0f;
constexpr float kAmbientAlpha = 0.15f;

// 一层阴影的令牌：颜色由主题给，强度与几何在这里定。
ShadowStyle layer(const Theme& theme, float blur, float offsetY, float alpha) {
    ShadowStyle style;
    style.color = theme.color(ColorRole::Shadow).withAlpha(alpha);
    style.blurRadius = blur;
    style.offset = Point{0.0f, offsetY};
    return style;
}

} // namespace

float popupShadowBleed() {
    // 阴影控件按"模糊半径 + 偏移"向外长，四边取最宽的那一份：窗口少留一点，最外围的
    // 阴影就会被窗口边缘切出一条直线。
    return (std::max)(kContactBlur + kContactOffsetY, kAmbientBlur + kAmbientOffsetY);
}

void paintPopupShadow(PaintContext& context, VisualHost& host, const Theme& theme,
                      const Shape& surface) {
    // 先环境层、再接触层：两层都压在容器下面，贴身处更深是它们叠加的结果。
    for (const ShadowStyle& token : {layer(theme, kAmbientBlur, kAmbientOffsetY, kAmbientAlpha),
                                     layer(theme, kContactBlur, kContactOffsetY, kContactAlpha)}) {
        const ShadowStyle shadow = host.resolveVisualShadow(token);
        if (!shadow.isEmpty()) {
            context.drawShadow(surface, shadow);
        }
    }
}

} // namespace jewel::style::md3
