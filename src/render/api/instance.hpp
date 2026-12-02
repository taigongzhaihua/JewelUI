#pragma once

#include <jewel/graphics/glyph_format.hpp>
#include <jewel/graphics/polygon_shape.hpp>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace jewel::render {

/// Which analytic distance function the pipeline evaluates. The value is baked
/// into the pipeline through a specialization constant, so a batch never mixes
/// kinds.
enum class SdfKind : std::uint32_t {
    Box = 0,
    Ellipse = 1,
    ConvexPolygon = 2,
};

/// Which paint the fragment shader applies. Also a specialization constant.
enum class MaterialKind : std::uint32_t {
    Solid = 0,
    Linear = 1,
    Radial = 2,
};

// The shader contract: these numbers are the specialization constants
// `SDF_KIND`/`MATERIAL_KIND` in shaders/ui.hlsl. Pinning them here turns an
// accidental renumbering into a build error instead of a wrong image.
static_assert(static_cast<std::uint32_t>(SdfKind::Box) == 0);
static_assert(static_cast<std::uint32_t>(SdfKind::Ellipse) == 1);
static_assert(static_cast<std::uint32_t>(SdfKind::ConvexPolygon) == 2);
static_assert(static_cast<std::uint32_t>(MaterialKind::Solid) == 0);
static_assert(static_cast<std::uint32_t>(MaterialKind::Linear) == 1);
static_assert(static_cast<std::uint32_t>(MaterialKind::Radial) == 2);

/// Half planes a convex polygon may carry, from the shared shape limit so the
/// tessellator and the instance layout can never drift apart. Concave polygons
/// take the path fallback, which is not implemented yet.
inline constexpr std::uint32_t kMaxPolygonEdges =
    static_cast<std::uint32_t>(jewel::kMaxPolygonEdges);
/// Gradient stops an instance carries. Longer gradients are resampled.
inline constexpr std::uint32_t kMaxGradientStops = 4;
/// Dash pattern runs an instance carries. Longer patterns render solid.
inline constexpr std::uint32_t kMaxDashRuns = 4;

/// How the item paints the outline. Also a specialization constant, so a stroke
/// never mixes with a fill inside one draw.
enum class ShapePaint : std::uint32_t {
    Fill = 0,
    /// A band of constant width centred on the outline.
    Stroke = 1,
    /// Four independently configured edges sharing one continuous band.
    Border = 2,
};

/// One GPU instance of the SDF quad, laid out exactly like `Instance` in
/// shaders/ui.hlsl. Every member starts on a 16-byte boundary so the HLSL
/// StructuredBuffer layout is identical.
///
/// All lengths are DIP in the shape's local space; `transform` maps them into
/// scene space.
struct alignas(16) InstanceData {
    /// x, y, width, height of the primitive's local box.
    float localBounds[4];
    /// Corner radii, clockwise from the top left.
    float radii[4];
    /// Corner smoothing, clockwise from the top left.
    float smoothing[4];

    /// Linear part of local -> scene, column major: m11, m12, m21, m22.
    float transform[4];
    /// dx, dy, opacity, unused.
    float translation[4];

    /// Convex half planes: nx, ny, offset, tangent origin. Unused slots hold a
    /// zero normal and a large positive offset so they never win the maximum.
    float edges[kMaxPolygonEdges][4];

    /// Gradient stop colours in linear straight-alpha space.
    float stopColors[kMaxGradientStops][4];
    /// Gradient stop positions, ascending, first at or below 0 and last at or
    /// above 1 for clamp spread.
    float stopOffsets[kMaxGradientStops];

    /// Linear: start.xy, end.xy. Radial: centre.xy, radius.xy.
    float axis[4];
    /// Radial focal point.xy, gradient spread, active stop count.
    float extra[4];

    /// Stroke width in local DIP, active dash run count, dash phase, flags
    /// (bit 0: the stroke width is non-scaling).
    float stroke[4];
    /// Dash runs as on/off lengths; zero padded past the active count.
    float dashPattern[kMaxDashRuns];
    /// Border widths: top, right, bottom, left in local DIP.
    float borderWidths[4];
    /// Border edge colours: top, right, bottom, left.
    float borderColors[4][4];
    /// Cumulative arc length at the start of each polygon edge.
    float edgeStarts[kMaxPolygonEdges];
    /// Outline perimeter, then three spare slots.
    float metrics[4];
};

static_assert(std::is_trivially_copyable_v<InstanceData>);
static_assert(sizeof(InstanceData) == 480, "InstanceData must match shaders/ui.hlsl");
static_assert(offsetof(InstanceData, localBounds) == 0);
static_assert(offsetof(InstanceData, radii) == 16);
static_assert(offsetof(InstanceData, smoothing) == 32);
static_assert(offsetof(InstanceData, transform) == 48);
static_assert(offsetof(InstanceData, translation) == 64);
static_assert(offsetof(InstanceData, edges) == 80);
static_assert(offsetof(InstanceData, stopColors) == 208);
static_assert(offsetof(InstanceData, stopOffsets) == 272);
static_assert(offsetof(InstanceData, axis) == 288);
static_assert(offsetof(InstanceData, extra) == 304);
static_assert(offsetof(InstanceData, stroke) == 320);
static_assert(offsetof(InstanceData, dashPattern) == 336);
static_assert(offsetof(InstanceData, borderWidths) == 352);
static_assert(offsetof(InstanceData, borderColors) == 368);
static_assert(offsetof(InstanceData, edgeStarts) == 432);
static_assert(offsetof(InstanceData, metrics) == 464);

/// How a glyph atlas page is sampled. The value comes from the shared glyph
/// format and is baked into the glyph pipeline as a specialization constant, so
/// the renderer and the rasterizer can never disagree.

/// Spread of the SDF encoding in pixels. FreeType's SDF renderer writes
/// `128 +- distance / spread * 127`, so the shader needs the same constant the
/// rasterizer used.
inline constexpr float kGlyphSdfSpread = 8.0f;

/// One positioned glyph quad. Laid out exactly like `Glyph` in
/// shaders/text.hlsl: 80 bytes, 16-byte aligned blocks.
struct alignas(16) GlyphInstance {
    /// x, y, width, height of the quad in the glyph's own space.
    float rect[4];
    /// u0, v0, u1, v1 inside the atlas page.
    float uv[4];
    /// Linear part of glyph -> scene, column major: m11, m12, m21, m22.
    float transform[4];
    /// Straight-alpha paint colour.
    float color[4];

    /// Scene offset applied after the linear transform (DIP).
    float translation[2];
    /// Atlas array layer the quad samples, 0..3.
    std::uint32_t layer = 0;
    /// GlyphFormat of the page this quad samples.
    std::uint32_t flags = 0;
};

static_assert(std::is_trivially_copyable_v<GlyphInstance>);
static_assert(sizeof(GlyphInstance) == 80, "GlyphInstance must match shaders/text.hlsl");
static_assert(offsetof(GlyphInstance, rect) == 0);
static_assert(offsetof(GlyphInstance, uv) == 16);
static_assert(offsetof(GlyphInstance, transform) == 32);
static_assert(offsetof(GlyphInstance, color) == 48);
static_assert(offsetof(GlyphInstance, translation) == 64);
static_assert(offsetof(GlyphInstance, layer) == 72);
static_assert(offsetof(GlyphInstance, flags) == 76);

} // namespace jewel::render
