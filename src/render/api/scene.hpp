#pragma once

#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/transform.hpp>

#include <algorithm>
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

    friend bool operator==(const ClearColor&, const ClearColor&) = default;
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

/// One offscreen composition group produced by `PaintContext::pushLayer`.
///
/// Layers nest: `parent` names the enclosing layer, `kRootLayer` means the target
/// itself. `firstItem`/`itemCount` delimit the shape items the layer covers, in
/// painter order, so a backend can render that slice into an offscreen texture and
/// composite it with `opacity`/`blurRadius`. Backends that do not composite layers
/// yet may ignore the list; the producer keeps the per-item opacity conservative
/// so the frame still looks right.
struct SceneLayer {
    /// Index of the enclosing layer, or `kRootLayer` for a top level group.
    static constexpr std::uint32_t kRootLayer = 0xFFFFFFFFu;

    std::uint32_t parent = kRootLayer;
    float opacity = 1.0f;
    /// Gaussian-like blur radius in DIP; 0 keeps the group sharp.
    float blurRadius = 0.0f;
    /// Scissor rectangle in scene space that was active when the group opened.
    std::optional<Rect> clip;
    /// First shape item the group covers, and how many it covers.
    std::uint32_t firstItem = 0;
    std::uint32_t itemCount = 0;
};

/// Compositor animation channels. The table is empty until the compositor owns
/// property animation (M6-S6.5); the field exists so producers and the render
/// thread agree on the frame layout early.
struct AnimationChannelTable {};

/// Gradient lookup textures. Empty until the compositor resamples gradients on
/// the render thread (M6-S6.5); until then the scene builder bakes gradient stops
/// into the shape instances.
struct GradientTable {};

/// Area of the target that changed since the previous frame. Used to invalidate
/// cached backdrops and scissored clears.
struct DamageRegion {
    /// True when the whole target has to be recomposited; `rects` is then
    /// informational.
    bool entireTarget = true;
    /// Union of `rects`; empty when nothing is damaged.
    Rect bounds;
    /// Individual damaged rectangles. Coarse unions are allowed.
    std::vector<Rect> rects;

    /// Adds one rectangle and grows `bounds`.
    void add(Rect rect) {
        if (!(rect.width > 0.0f) || !(rect.height > 0.0f)) {
            return;
        }
        if (rects.empty()) {
            bounds = rect;
        } else {
            const float left = std::min(bounds.x, rect.x);
            const float top = std::min(bounds.y, rect.y);
            const float right = std::max(bounds.right(), rect.right());
            const float bottom = std::max(bounds.bottom(), rect.bottom());
            bounds = Rect{left, top, right - left, bottom - top};
        }
        rects.push_back(rect);
    }

    void clear() {
        entireTarget = true;
        bounds = Rect{};
        rects.clear();
    }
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
    /// Layout size the scene was built from. Equal to `viewport` until layout and
    /// presentation decouple (asynchronous resize, M6-S7.2).
    Size layoutSize;
    /// Device pixels per DIP; the encoder converts clip rectangles and AA widths
    /// with it.
    float dpiScale = 1.0f;
    /// Painter's order: later items cover earlier ones.
    std::vector<ShapeItem> items;
    /// Composition groups; each covers a contiguous slice of `items`.
    std::vector<SceneLayer> layers;
    /// Glyph runs. They paint after `items`: interleaving shapes and text needs the
    /// compositor's unified item stream (M5), so until then text always sits on top.
    std::vector<GlyphItem> glyphs;
    /// Atlas pages referenced by `glyphs`, keyed by GlyphQuad::page.
    std::vector<AtlasPageSnapshot> atlasPages;
    /// Compositor animation channels and gradient lookup textures (M6-S6.5).
    AnimationChannelTable channels;
    GradientTable gradients;
    /// What changed since the previous frame.
    DamageRegion damage;
};

} // namespace jewel::render
