#pragma once

#include <cstdint>
#include <vector>

#include <render/api/instance.hpp>
#include <render/api/scene.hpp>

namespace jewel::render {

/// Everything that forces a new draw call inside one target.
struct BatchKey {
    SdfKind sdfKind = SdfKind::Box;
    MaterialKind materialKind = MaterialKind::Solid;
    ShapePaint paint = ShapePaint::Fill;
    /// Scissor rectangle in device pixels; only meaningful when `clipped`.
    bool clipped = false;
    std::int32_t left = 0;
    std::int32_t top = 0;
    std::int32_t right = 0;
    std::int32_t bottom = 0;

    friend bool operator==(const BatchKey&, const BatchKey&) = default;
};

struct DrawBatch {
    BatchKey key;
    std::uint32_t firstInstance = 0;
    std::uint32_t instanceCount = 0;
};

struct SceneStats {
    /// Items the snapshot carried.
    std::uint32_t submitted = 0;
    /// Items that reached the instance buffer.
    std::uint32_t drawn = 0;
    /// Items dropped because they cannot be drawn or cannot be seen.
    std::uint32_t dropped = 0;
    /// Drawn items that carry a scissor rectangle.
    std::uint32_t clipped = 0;
};

/// Flattened, GPU-ready form of a SceneSnapshot: instances in submission order
/// plus the draw calls that cover them. Painting order is preserved, so adjacent
/// items with equal keys merge and nothing is reordered.
struct BuiltScene {
    std::vector<InstanceData> instances;
    std::vector<DrawBatch> batches;
    SceneStats stats;
};

/// Rounds a DIP length to whole device pixels, rounding outwards so clips and
/// bounds never shrink.
std::int32_t pixelCeil(float dip, float dpiScale) noexcept;
std::int32_t pixelFloor(float dip, float dpiScale) noexcept;

/// Pure CPU work: culling, shape flattening, gradient resampling and batching.
BuiltScene buildScene(const SceneSnapshot& scene);

} // namespace jewel::render
