#pragma once

#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/transform.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <render/api/instance.hpp>
#include <vector>

namespace jewel::render {

/// Linear RGBA colour; the backend encodes it for the swapchain format.
struct ClearColor {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

/// One analytic shape painted into the scene. The UI layer produces these; the
/// render thread turns them into GPU instances and never touches the visual tree.
///
/// One item is one paint operation. A filled card with an outline publishes a
/// fill item followed by a stroke item, which keeps the batch key, the culling and
/// the instance layout uniform.
struct ShapeItem {
    Shape shape;
    /// Straight-alpha paint. `None` culls the item.
    Brush brush;
    /// Maps the shape's own space into scene space (DIP).
    Transform2D transform = Transform2D::identity();
    /// Multiplied with the paint opacity; 0 culls the item.
    float opacity = 1.0f;
    /// Axis aligned clip in scene space, applied as a scissor rectangle.
    std::optional<Rect> clip;

    /// Which part of the shape this item paints.
    ShapePaint paint = ShapePaint::Fill;
    /// Width, joins and dashes for `ShapePaint::Stroke`; its own brush is the
    /// paint, so `brush` above stays unused for strokes.
    StrokeStyle stroke;
    /// Per-edge widths, paints and dashes for `ShapePaint::Border`.
    BorderStyle border;
};

/// A positioned glyph quad sampling a region of an atlas page.
struct GlyphQuad {
    /// Quad in the glyph's own space; usually (0, 0, width, height) in DIP.
    Rect bounds{};
    /// Normalized region inside the page.
    Rect uv{};
    /// Glyph space to scene space (DIP); rotation and scale live here.
    Transform2D transform = Transform2D::identity();
    /// Straight-alpha paint.
    Color color{1.0f, 1.0f, 1.0f, 1.0f};
    /// Atlas array layer to sample, 0..3. Chosen by whoever builds the atlas.
    std::uint32_t layer = 0;
};

/// Glyphs that share one atlas format and clip rectangle; they batch together.
struct GlyphItem {
    GlyphFormat format = GlyphFormat::Alpha8;
    /// Axis aligned clip in scene space, applied as a scissor rectangle.
    std::optional<Rect> clip;
    /// Glyphs in submission order.
    std::vector<GlyphQuad> glyphs;
};

/// Atlas layers one texture array holds. Producers must keep GlyphQuad::layer and
/// AtlasPageSnapshot::layer below this; the backend silently drops the rest.
inline constexpr std::uint32_t kMaxAtlasLayers = 4;

/// Snapshot of one CPU atlas page. The backend re-uploads a page only when its
/// version changed, so a static frame costs nothing but a pointer copy.
struct AtlasPageSnapshot {
    /// Producer side page id; only used to track uploaded versions.
    std::uint32_t id = 0;
    /// Array layer the page lives in, 0..3. GlyphQuad::layer selects it.
    std::uint32_t layer = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    GlyphFormat format = GlyphFormat::Alpha8;
    std::uint64_t version = 0;
    /// Tightly packed rows: 1 byte per pixel for Alpha8/Distance, 4 for Color.
    std::shared_ptr<const std::vector<std::uint8_t>> pixels;
};

/// Immutable per-frame description handed to the render thread. Layers, clip
/// stacks and damage regions arrive with the compositor.
struct SceneSnapshot {
    ClearColor clearColor{0.055f, 0.063f, 0.078f, 1.0f};
    /// Bumped on every resize/DPI/theme change so the backend can drop state that
    /// was derived from the previous viewport.
    std::uint64_t epoch = 0;
    /// Target size in DIP; scene coordinates are DIP too.
    Size viewport;
    /// Device pixels per DIP; the encoder converts clip rectangles and AA widths
    /// with it.
    float dpiScale = 1.0f;
    /// Painter's order: later items cover earlier ones.
    std::vector<ShapeItem> items;
    /// Glyph runs. They paint after `items`: interleaving shapes and text needs the
    /// compositor's unified item stream (M5), so until then text always sits on top.
    std::vector<GlyphItem> glyphs;
    /// Atlas pages referenced by `glyphs`, keyed by GlyphQuad::page.
    std::vector<AtlasPageSnapshot> atlasPages;
};

} // namespace jewel::render
