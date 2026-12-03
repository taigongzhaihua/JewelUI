#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/blur_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/style/active_design.hpp>
#include <jewel/style/theme.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace jewel {

namespace {

using style::ColorScheme;

/// Linear-space blend, `amount` 0 keeps `from` and 1 gives `to`.
Color mix(Color from, Color to, float amount) {
    const float t = std::clamp(amount, 0.0f, 1.0f);
    return Color{from.r + (to.r - from.r) * t,
                 from.g + (to.g - from.g) * t,
                 from.b + (to.b - from.b) * t,
                 from.a + (to.a - from.a) * t};
}

/// Perceived lightness of a linear colour, used to pick a legible foreground.
float luminance(const Color& color) {
    return 0.2126f * color.r + 0.7152f * color.g + 0.0722f * color.b;
}

/// Black or white, whichever reads better on `background` (WCAG contrast ratio).
Color legibleOn(const Color& background) {
    const float level = luminance(background);
    const float withBlack = (level + 0.05f) / 0.05f;
    const float withWhite = 1.05f / (level + 0.05f);
    return withBlack >= withWhite ? Color::fromHex(0x000000) : Color::fromHex(0xFFFFFF);
}

ColorScheme
schemeFor(const style::DesignTokens& tokens, ThemeMode mode, style::ContrastLevel contrast) {
    ColorScheme base = mode == ThemeMode::Dark ? tokens.dark : tokens.light;
    switch (contrast) {
    case style::ContrastLevel::Standard:
        return base;
    case style::ContrastLevel::High:
        return tokens.highContrast;
    case style::ContrastLevel::Medium:
        break;
    }
    // Medium: half way to the pack's high-contrast scheme, role by role.
    for (std::size_t index = 0; index < style::kColorRoleCount; ++index) {
        base.roles[index] = mix(base.roles[index], tokens.highContrast.roles[index], 0.5f);
    }
    return base;
}

/// Applies an accent to the roles that are derived from the primary colour.
///
/// This is a documented approximation: the real tonal palette derivation (HCT,
/// dynamic colour) arrives with the MD3 pack in S4.2, but every role a control can
/// read is set here, so an accent never leaves a scheme half-applied.
void applyAccent(ColorScheme& scheme, Color accent, bool dark) {
    const Color surface = scheme[style::ColorRole::Surface];
    const Color container =
        mix(dark ? Color::fromHex(0x000000) : surface, accent, dark ? 0.55f : 0.78f);
    const Color onAccent = legibleOn(accent);
    const Color onContainer = legibleOn(container);

    scheme[style::ColorRole::Primary] = accent;
    scheme[style::ColorRole::OnPrimary] = onAccent;
    scheme[style::ColorRole::PrimaryContainer] = container;
    scheme[style::ColorRole::OnPrimaryContainer] = onContainer;
    scheme[style::ColorRole::Secondary] = accent;
    scheme[style::ColorRole::OnSecondary] = onAccent;
    scheme[style::ColorRole::SecondaryContainer] = container;
    scheme[style::ColorRole::OnSecondaryContainer] = onContainer;
    scheme[style::ColorRole::Tertiary] = accent;
    scheme[style::ColorRole::OnTertiary] = onAccent;
    scheme[style::ColorRole::TertiaryContainer] = container;
    scheme[style::ColorRole::OnTertiaryContainer] = onContainer;
    scheme[style::ColorRole::InversePrimary] = mix(surface, accent, 0.6f);
}

} // namespace

struct Theme::Data {
    const style::DesignTokens* tokens = nullptr;
    ThemeMode mode = ThemeMode::Light;
    style::ContrastLevel contrast = style::ContrastLevel::Standard;
    float motionScale = 1.0f;
    float densityScale = 1.0f;
    bool hasAccent = false;
    Color accent;
    /// Derived tables, so every lookup is a plain array read.
    style::ColorScheme scheme;
    std::array<style::ElevationStyle, style::kElevationCount> elevation{};
    std::array<style::MotionSpec, style::kMotionTokenCount> motion{};
    style::SurfaceMaterials materials;
};

std::shared_ptr<const Theme::Data> Theme::create(const style::DesignTokens& tokens,
                                                 ThemeMode mode,
                                                 style::ContrastLevel contrast,
                                                 float motionScale,
                                                 float densityScale,
                                                 bool hasAccent,
                                                 Color accent) {
    auto data = std::make_shared<Theme::Data>();
    data->tokens = &tokens;
    data->mode = mode;
    data->contrast = contrast;
    data->motionScale = (std::max)(motionScale, 0.0f);
    data->densityScale = (std::max)(densityScale, 0.0f);
    data->hasAccent = hasAccent;
    data->accent = accent;
    data->scheme = schemeFor(tokens, mode, contrast);
    if (hasAccent) {
        applyAccent(data->scheme, accent, mode == ThemeMode::Dark);
    }

    const Color primary = data->scheme[style::ColorRole::Primary];
    const Color surface = data->scheme[style::ColorRole::Surface];
    for (std::size_t index = 0; index < style::kElevationCount; ++index) {
        style::ElevationStyle entry = tokens.elevation[index];
        entry.surface = SolidBrush{mix(surface, primary, entry.surfaceTint)};
        data->elevation[index] = entry;
    }

    data->materials = tokens.surfaceMaterials;
    if (contrast == style::ContrastLevel::High) {
        // Translucency cuts contrast against whatever happens to be behind the
        // surface, so high contrast always paints flat.
        data->materials = style::SurfaceMaterials{};
    }

    for (std::size_t index = 0; index < style::kMotionTokenCount; ++index) {
        style::MotionSpec spec = tokens.motion[index];
        // A zero scale means "reduced motion": instantaneous, not merely fast.
        spec.duration = style::Duration{static_cast<std::int64_t>(
            std::llround(static_cast<double>(spec.duration.count()) * data->motionScale))};
        data->motion[index] = spec;
    }
    return data;
}

namespace {

const style::DesignTokens& activeTokens() noexcept {
    return style::ActiveDesign::tokens();
}

} // namespace

Theme::Theme()
    : data_(Theme::create(activeTokens(),
                          ThemeMode::Light,
                          style::ContrastLevel::Standard,
                          1.0f,
                          1.0f,
                          false,
                          Color{})) {}

Theme::Theme(std::shared_ptr<const Data> data) noexcept : data_(std::move(data)) {}

Theme Theme::light() {
    return fromTokens(activeTokens(), ThemeMode::Light);
}

Theme Theme::dark() {
    return fromTokens(activeTokens(), ThemeMode::Dark);
}

Theme Theme::highContrast() {
    return fromTokens(activeTokens(), ThemeMode::Light).withContrast(style::ContrastLevel::High);
}

Theme Theme::fromTokens(const style::DesignTokens& tokens, ThemeMode mode) {
    return Theme(Theme::create(
        tokens, mode, style::ContrastLevel::Standard, 1.0f, tokens.densityScale, false, Color{}));
}

Color Theme::color(style::ColorRole role) const {
    return data_->scheme[role];
}

Brush Theme::brush(style::ColorRole role) const {
    return SolidBrush{color(role)};
}

const style::SurfaceMaterial& Theme::surfaceMaterial(style::ColorRole role) const {
    return data_->materials[role];
}

Brush Theme::surfaceBrush(style::ColorRole role) const {
    const style::SurfaceMaterial& material = surfaceMaterial(role);
    const Color tint = color(role);
    switch (material.kind) {
    case style::MaterialKind::Solid:
        break;
    case style::MaterialKind::Blur:
        return BlurBrush{material.blurRadius, material.edge};
    case style::MaterialKind::Acrylic:
        return AcrylicBrush{tint.withAlpha(material.tintOpacity),
                            material.blurRadius,
                            material.noiseOpacity,
                            1.0f,
                            material.luminosity,
                            material.saturation,
                            material.edge};
    }
    return SolidBrush{tint};
}

const style::TypeStyle& Theme::typography(style::TypeScale scale) const {
    return data_->tokens->typography[static_cast<std::size_t>(scale)];
}

float Theme::cornerRadius(style::ShapeScale scale) const {
    return data_->tokens->shape.radius(scale);
}

float Theme::cornerRadius(style::ShapeScale scale, float shorterSide) const {
    return data_->tokens->shape.radius(scale, shorterSide);
}

const style::ElevationStyle& Theme::elevation(style::ElevationLevel level) const {
    return data_->elevation[static_cast<std::size_t>(level)];
}

style::MotionSpec Theme::motion(style::MotionToken token) const {
    return data_->motion[static_cast<std::size_t>(token)];
}

float Theme::stateLayerOpacity(style::StateLayer layer) const {
    return data_->tokens->stateLayers.opacity(layer);
}

float Theme::density() const {
    return data_->densityScale;
}

style::WindowBackdrop Theme::windowBackdrop() const {
    return data_->tokens->defaultBackdrop;
}

ThemeMode Theme::mode() const {
    return data_->mode;
}

style::ContrastLevel Theme::contrast() const {
    return data_->contrast;
}

float Theme::motionScale() const {
    return data_->motionScale;
}

std::string_view Theme::packName() const {
    return data_->tokens->name;
}

const style::DesignTokens& Theme::tokens() const {
    return *data_->tokens;
}

Theme Theme::withAccent(Color accent) const {
    return Theme(Theme::create(*data_->tokens,
                               data_->mode,
                               data_->contrast,
                               data_->motionScale,
                               data_->densityScale,
                               true,
                               accent));
}

Theme Theme::withMode(ThemeMode mode) const {
    if (mode == ThemeMode::System) {
        // There is no platform theme source yet, so a snapshot cannot resolve it.
        mode = data_->mode;
    }
    if (mode == data_->mode) {
        return *this;
    }
    return Theme(Theme::create(*data_->tokens,
                               mode,
                               data_->contrast,
                               data_->motionScale,
                               data_->densityScale,
                               data_->hasAccent,
                               data_->accent));
}

Theme Theme::withContrast(style::ContrastLevel level) const {    return Theme(Theme::create(*data_->tokens,
                               data_->mode,
                               level,
                               data_->motionScale,
                               data_->densityScale,
                               data_->hasAccent,
                               data_->accent));
}

Theme Theme::withMotionScale(float scale) const {
    return Theme(Theme::create(*data_->tokens,
                               data_->mode,
                               data_->contrast,
                               scale,
                               data_->densityScale,
                               data_->hasAccent,
                               data_->accent));
}

Theme Theme::withDensity(float scale) const {
    return Theme(Theme::create(*data_->tokens,
                               data_->mode,
                               data_->contrast,
                               data_->motionScale,
                               scale,
                               data_->hasAccent,
                               data_->accent));
}

} // namespace jewel
