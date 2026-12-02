#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>

#include <cstddef>
#include <cstdint>

namespace jewel::style {

/// Semantic colour roles (design 08 §4.1). Roles are meaning, not components:
/// there is no `ButtonHoverBackground`, hover is expressed with a state layer on
/// top of `OnSurface`/`Primary`.
enum class ColorRole : std::uint8_t {
    Primary,
    OnPrimary,
    PrimaryContainer,
    OnPrimaryContainer,
    Secondary,
    OnSecondary,
    SecondaryContainer,
    OnSecondaryContainer,
    Tertiary,
    OnTertiary,
    TertiaryContainer,
    OnTertiaryContainer,
    Surface,
    OnSurface,
    SurfaceVariant,
    OnSurfaceVariant,
    SurfaceDim,
    SurfaceBright,
    SurfaceContainerLowest,
    SurfaceContainerLow,
    SurfaceContainer,
    SurfaceContainerHigh,
    SurfaceContainerHighest,
    Outline,
    OutlineVariant,
    Error,
    OnError,
    ErrorContainer,
    OnErrorContainer,
    Shadow,
    Scrim,
    InverseSurface,
    InverseOnSurface,
    InversePrimary
};

inline constexpr std::size_t kColorRoleCount = 34;
static_assert(static_cast<std::size_t>(ColorRole::InversePrimary) == kColorRoleCount - 1);

/// Type ramp steps (design 08 §5.2).
enum class TypeScale : std::uint8_t {
    DisplayLarge,
    DisplayMedium,
    DisplaySmall,
    HeadlineLarge,
    HeadlineMedium,
    HeadlineSmall,
    TitleLarge,
    TitleMedium,
    TitleSmall,
    BodyLarge,
    BodyMedium,
    BodySmall,
    LabelLarge,
    LabelMedium,
    LabelSmall
};

inline constexpr std::size_t kTypeScaleCount = 15;
static_assert(static_cast<std::size_t>(TypeScale::LabelSmall) == kTypeScaleCount - 1);

/// Corner radii steps (design 08 §5.3). `Full` is proportional, not a length.
enum class ShapeScale : std::uint8_t { None, ExtraSmall, Small, Medium, Large, ExtraLarge, Full };

inline constexpr std::size_t kShapeScaleCount = 7;
static_assert(static_cast<std::size_t>(ShapeScale::Full) == kShapeScaleCount - 1);

enum class ElevationLevel : std::uint8_t { Level0, Level1, Level2, Level3, Level4, Level5 };

inline constexpr std::size_t kElevationCount = 6;
static_assert(static_cast<std::size_t>(ElevationLevel::Level5) == kElevationCount - 1);

/// Interactive state layers (design 08 §5.5).
enum class StateLayer : std::uint8_t { Hover, Focus, Pressed, Dragged };

inline constexpr std::size_t kStateLayerCount = 4;
static_assert(static_cast<std::size_t>(StateLayer::Dragged) == kStateLayerCount - 1);

/// Motion tokens (design 08 §5.6).
enum class MotionToken : std::uint8_t {
    Emphasized,
    EmphasizedDecelerate,
    EmphasizedAccelerate,
    Standard,
    StandardDecelerate,
    StandardAccelerate,
    Linear
};

inline constexpr std::size_t kMotionTokenCount = 7;
static_assert(static_cast<std::size_t>(MotionToken::Linear) == kMotionTokenCount - 1);

/// How far a theme departs from the pack's standard contrast scheme.
enum class ContrastLevel : std::uint8_t { Standard, Medium, High };

} // namespace jewel::style
