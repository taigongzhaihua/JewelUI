#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>
#include <memory>
#include <optional>

#include <jewel/core/export.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel {

struct SolidBrush;
struct LinearGradientBrush;
struct RadialGradientBrush;
struct SweepGradientBrush;
struct ImageBrush;
struct BlurBrush;
struct AcrylicBrush;

/// How a background brush treats the edges of its source.
enum class EdgeMode { Clamp, Mirror, Wrap };

enum class BrushType { None, Solid, Linear, Radial, Sweep, Image, Blur, Acrylic };

/// Immutable, type-erased paint. Every drawing entry point takes a Brush: no API
/// accepts a Color or a Bitmap directly, so new brush kinds never change a
/// signature.
///
/// Copies are cheap (shared payload) and safe to move across threads. Equality
/// and hash() compare content, so a Brush is a stable material cache key.
class JEWEL_API Brush {
public:
    /// No paint: fully transparent.
    Brush() noexcept = default;
    static Brush none() noexcept { return Brush{}; }

    bool isNone() const noexcept { return data_ == nullptr; }
    BrushType type() const noexcept;

    /// Multiplies the paint's alpha in linear space. Composing calls multiply.
    Brush withOpacity(float opacity) const;
    /// Applies `transform` on top of the brush's own transform, in the space the
    /// brush is painted in. Solids and background brushes are unaffected.
    Brush transformed(const Transform2D& transform) const;

    /// Uniform opacity applied on top of the payload's own alphas.
    float opacity() const noexcept;

    /// The single colour this paint collapses to when only one colour is
    /// available: solids keep theirs, gradients report their first stop, and
    /// brushes that need bound resources (image, blur, acrylic) report nothing.
    /// The brush's own opacity is not applied; callers fold it in when they can.
    std::optional<Color> flatColor() const;

    /// The payload, or nullptr when this brush is of another type.
    const SolidBrush* asSolid() const noexcept;
    const LinearGradientBrush* asLinearGradient() const noexcept;
    const RadialGradientBrush* asRadialGradient() const noexcept;
    const SweepGradientBrush* asSweepGradient() const noexcept;
    const ImageBrush* asImage() const noexcept;
    const BlurBrush* asBlur() const noexcept;
    const AcrylicBrush* asAcrylic() const noexcept;

    /// True when the brush needs a transform that cannot be inverted; the
    /// renderer falls back to a solid colour for such brushes.
    bool hasDegenerateTransform() const noexcept;

    friend bool operator==(const Brush& lhs, const Brush& rhs) noexcept;
    friend bool operator!=(const Brush& lhs, const Brush& rhs) noexcept { return !(lhs == rhs); }

    std::size_t hash() const noexcept;

private:
    struct Data;
    explicit Brush(std::shared_ptr<const Data> data) noexcept : data_(std::move(data)) {}

    static Brush fromSolid(SolidBrush brush);
    static Brush fromLinear(LinearGradientBrush brush);
    static Brush fromRadial(RadialGradientBrush brush);
    static Brush fromSweep(SweepGradientBrush brush);
    static Brush fromImage(ImageBrush brush);
    static Brush fromBlur(BlurBrush brush);
    static Brush fromAcrylic(AcrylicBrush brush);

    std::shared_ptr<const Data> data_;

    friend struct SolidBrush;
    friend struct LinearGradientBrush;
    friend struct RadialGradientBrush;
    friend struct SweepGradientBrush;
    friend struct ImageBrush;
    friend struct BlurBrush;
    friend struct AcrylicBrush;
};

} // namespace jewel
