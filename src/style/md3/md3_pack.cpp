// Assembling the token table is a pack's whole job: it owns the values, while the
// runtime owns the meaning. Nothing here is stateful, so the table is a function-local
// static and there is no global construction order to depend on (design 08 §3.2).

#include <jewel/style/md3.hpp>

#include "md3_tokens.hpp"

namespace jewel::style::md3 {

namespace {

std::array<ElevationStyle, kElevationCount> elevationLevels() {
    // Design 08 §5.4: shadow metrics in DIP and the tonal surface ratio per level.
    return {
        detail::elevationStep(0.0f, 0.0f, 0.0f, 0.00f),   // Level0
        detail::elevationStep(1.0f, 1.0f, 0.12f, 0.05f),  // Level1
        detail::elevationStep(3.0f, 2.0f, 0.16f, 0.08f),  // Level2
        detail::elevationStep(6.0f, 3.0f, 0.19f, 0.11f),  // Level3
        detail::elevationStep(8.0f, 4.0f, 0.21f, 0.12f),  // Level4
        detail::elevationStep(12.0f, 6.0f, 0.24f, 0.14f), // Level5
    };
}

DesignTokens makeTokens() {
    DesignTokens tokens;
    tokens.name = Design::name();
    tokens.light = detail::lightScheme();
    tokens.dark = detail::darkScheme();
    tokens.highContrast = detail::highContrastScheme();
    tokens.typography = detail::typeScale();
    tokens.shape = detail::shape();
    tokens.elevation = elevationLevels();
    tokens.motion = detail::motion();
    tokens.stateLayers = StateLayerTokens{0.08f, 0.12f, 0.12f, 0.16f};
    tokens.densityScale = 1.0f;
    tokens.defaultBackdrop = WindowBackdrop::None;
    tokens.accent = tokens.light[ColorRole::Primary];
    // MD3 surfaces are flat tonal fills; the material layer stays unused so a Fluent 2
    // style pack is the only one that turns translucency on.
    return tokens;
}

} // namespace

const DesignTokens& Design::tokens() noexcept {
    static const DesignTokens tokens = makeTokens();
    return tokens;
}

} // namespace jewel::style::md3
