#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/geometry.hpp>

namespace jewel {

/// What a widget's paint calls are recorded into.
///
/// M3-S3.1 only carries the description of the target; the drawing entry points
/// (`drawShape`, `drawText`, clips and layers, design 05 §6.1) arrive with the
/// display list in M3-S3.4. Widgets only pass the reference along, so extending
/// this class later does not change any paint signature.
class JEWEL_API PaintContext {
public:
    PaintContext() noexcept = default;

    explicit PaintContext(Size targetSize, float dpiScale = 1.0f) noexcept
        : targetSize_(targetSize), dpiScale_(dpiScale > 0.0f ? dpiScale : 1.0f) {}

    /// Size of the surface being painted, in DIP.
    Size targetSize() const noexcept { return targetSize_; }

    /// Device pixels per DIP for this target.
    float dpiScale() const noexcept { return dpiScale_; }

private:
    Size targetSize_;
    float dpiScale_ = 1.0f;
};

} // namespace jewel
