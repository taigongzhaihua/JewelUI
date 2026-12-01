#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/transform.hpp>

#include <render/api/instance.hpp>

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
};

} // namespace jewel::render
