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
    // 表面是平涂的语义表面，不依赖 Mica/Acrylic；材质层保持默认实色。
    return tokens;
}

} // namespace

const DesignTokens& Design::tokens() noexcept {
    static const DesignTokens tokens = makeTokens();
    return tokens;
}

} // namespace jewel::style::everyday
