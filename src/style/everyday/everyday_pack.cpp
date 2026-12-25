// 装配 token 表是设计包的全部职责：包拥有数值，运行时拥有语义。表是函数内静态，
// 不存在全局构造顺序依赖（设计 10 §2、§9）。

#include <jewel/style/everyday.hpp>

#include "everyday_tokens.hpp"

namespace jewel::style::everyday {

namespace {

DesignTokens makeTokens() {
    DesignTokens tokens;
    tokens.name = Design::name();
    tokens.light = detail::lightScheme();
    tokens.dark = detail::darkScheme();
    tokens.highContrast = detail::highContrastScheme();
    tokens.typography = detail::typeScale();
    tokens.shape = detail::shape();
    tokens.elevation = detail::elevation();
    tokens.motion = detail::motion();
    tokens.densityScale = 1.0f;
    tokens.defaultBackdrop = WindowBackdrop::None;
    tokens.accent = tokens.light[ColorRole::Primary];
    // 浮层窗口由分层窗口逐像素交给系统合成，最终合成不在 Vulkan 中完成，
    // 无法采样窗口背后的像素做窗口级模糊。因此本包不声明任何 Acrylic/Blur
    // 表面材质：浮层只用接近不透明的纯色色调与中性阴影建立层次。
    return tokens;
}

} // namespace

const DesignTokens& Design::tokens() noexcept {
    static const DesignTokens tokens = makeTokens();
    return tokens;
}

} // namespace jewel::style::everyday
