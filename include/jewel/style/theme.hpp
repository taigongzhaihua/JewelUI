#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/style/color_role.hpp>
#include <jewel/style/design_pack.hpp>
#include <jewel/style/elevation.hpp>
#include <jewel/style/motion_spec.hpp>
#include <jewel/style/shape_scale.hpp>
#include <jewel/style/type_style.hpp>

#include <cstdint>
#include <memory>
#include <string_view>

namespace jewel {

enum class ThemeMode : std::uint8_t { Light, Dark, System };

/// Runtime theme: an immutable snapshot of the design pack's tokens with the
/// current mode, accent and accessibility knobs applied (design 05 §8.2).
///
/// Copies share one payload, so passing a theme around is cheap and a widget can
/// hold one without copying tables. Every `with*` returns a *new* snapshot and
/// leaves the receiver untouched, which is what makes a theme switch atomic: the
/// window swaps one pointer.
class JEWEL_API Theme {
public:
    /// Active pack's light scheme.
    static Theme light();
    /// Active pack's dark scheme.
    static Theme dark();
    /// Active pack's high-contrast scheme.
    static Theme highContrast();

    /// Snapshot of `tokens` in `mode`; the entry point packs and tests use.
    static Theme fromTokens(const style::DesignTokens& tokens, ThemeMode mode = ThemeMode::Light);

    Theme();

    Color color(style::ColorRole role) const;
    /// Solid brush of `role`: the colour itself, for text, icons and tints.
    Brush brush(style::ColorRole role) const;
    /// Recipe a surface role paints its *fill* with (design 08 §5.8).
    const style::SurfaceMaterial& surfaceMaterial(style::ColorRole role) const;
    /// Fill of a surface role: solid for a plain role, otherwise the blur or acrylic
    /// material the pack asked for, tinted with the role's colour.
    Brush surfaceBrush(style::ColorRole role) const;
    const style::TypeStyle& typography(style::TypeScale scale) const;
    /// Fixed radius of a shape step; `Full` returns 0, use the two-argument form.
    float cornerRadius(style::ShapeScale scale) const;
    /// Radius of any step, resolving `Full` against the control's shorter side.
    float cornerRadius(style::ShapeScale scale, float shorterSide) const;
    const style::ElevationStyle& elevation(style::ElevationLevel level) const;
    /// Motion spec with `motionScale()` already applied to the duration.
    style::MotionSpec motion(style::MotionToken token) const;
    float stateLayerOpacity(style::StateLayer layer) const;
    /// Spacing multiplier of the pack (`1.0` is standard).
    float density() const;
    /// Backdrop the window should use; `Auto` resolves to the pack's choice.
    style::WindowBackdrop windowBackdrop() const;

    ThemeMode mode() const;
    style::ContrastLevel contrast() const;
    /// `0` disables motion, `1` is the pack's timing.
    float motionScale() const;
    /// Name of the pack these tokens come from.
    std::string_view packName() const;
    /// The whole token table, for controls that need more than one lookup.
    const style::DesignTokens& tokens() const;

    /// Replaces the accent roles derived from `accent`; other roles are untouched.
    Theme withAccent(Color accent) const;
    /// Same tokens, accent and accessibility knobs, other light/dark mode. The
    /// contrast and motion settings carry over, so a mode switch keeps them.
    Theme withMode(ThemeMode mode) const;
    /// `Medium` interpolates half way to the pack's high-contrast scheme, `High`
    /// uses it as is.
    Theme withContrast(style::ContrastLevel level) const;
    /// `0` makes every motion token instantaneous; values above 1 slow motion down.
    Theme withMotionScale(float scale) const;
    /// Overrides the pack's spacing multiplier.
    Theme withDensity(float scale) const;

private:
    struct Data;

    explicit Theme(std::shared_ptr<const Data> data) noexcept;

    /// Builds one snapshot: resolves the scheme, the tonal elevation surfaces and
    /// the motion durations once, so lookups stay array reads.
    static std::shared_ptr<const Data> create(const style::DesignTokens& tokens,
                                              ThemeMode mode,
                                              style::ContrastLevel contrast,
                                              float motionScale,
                                              float densityScale,
                                              bool hasAccent,
                                              Color accent);

    std::shared_ptr<const Data> data_;

    /// Two themes are equal when they are the same snapshot: a mode/accent change
    /// builds a new payload, so comparing pointers is the identity a theme switch
    /// actually needs.
    friend bool operator==(const Theme& lhs, const Theme& rhs) noexcept {
        return lhs.data_ == rhs.data_;
    }

    friend bool operator!=(const Theme& lhs, const Theme& rhs) noexcept { return !(lhs == rhs); }
};

} // namespace jewel
