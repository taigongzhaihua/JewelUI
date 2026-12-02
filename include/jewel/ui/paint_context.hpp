#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/graphics/brush.hpp>
#include <jewel/graphics/geometry.hpp>
#include <jewel/graphics/image_brush.hpp>
#include <jewel/graphics/shape.hpp>
#include <jewel/graphics/stroke_style.hpp>
#include <jewel/graphics/transform.hpp>
#include <jewel/text/text_layout.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace jewel {

namespace detail {
struct DisplayListData;
struct PaintRecorder;
class PaintAccess;
} // namespace detail

/// What one recorded instruction does. The display list is a flat stream: clip
/// and layer markers bracket the draw commands they apply to, so playback is a
/// single pass over a small state stack.
enum class PaintCommandKind : std::uint8_t {
    /// `shape` painted with `brush`; `stroked` adds the `stroke` outline.
    Shape,
    /// Glyphs of `text` placed at `origin`.
    Text,
    /// `image` stretched into `destination`.
    Image,
    PushClip,
    PopClip,
    PushLayer,
    PopLayer,
};

/// One immutable paint instruction, expressed in the coordinates of the recorder
/// that produced it. `transform` is the transform stack at submission time, so the
/// scene builder only composes it with the environment the list is played in.
struct PaintCommand {
    PaintCommandKind kind = PaintCommandKind::Shape;

    /// Shape and clip geometry.
    Shape shape;
    /// Fill paint for shapes, tint for text.
    Brush brush;
    /// Outline for `Shape` commands; ignored unless `stroked`.
    StrokeStyle stroke;
    bool stroked = false;

    /// Text to paint and where its top left corner goes.
    TextLayout text;
    Point origin;

    /// Image paint.
    ImageBrush image;
    Rect destination;

    /// Opacity the command's layer opens with; 1 paints into the parent layer.
    float opacity = 1.0f;
    /// Backdrop blur radius in DIP for `PushLayer`; 0 keeps the layer sharp.
    float blurRadius = 0.0f;

    /// Recording space to the recording's parent space.
    Transform2D transform = Transform2D::identity();
};

/// Inputs a `DisplayList` was recorded from. A cached list stays reusable as long
/// as the widget reports the same key; a compositor-only change (opacity,
/// transform, clip) moves none of them, which is what keeps such frames from
/// re-recording anything.
struct DisplayListKey {
    /// `Widget::paintVersion()`; moves when the widget has to draw differently.
    std::uint64_t paintVersion = 0;
    /// `Widget::arrangeVersion()`; a new slot can change what a paint draws.
    std::uint64_t arrangeVersion = 0;
    /// Device pixels per DIP the geometry was recorded at.
    float dpiScale = 1.0f;
    /// Size of the box the list paints into, in DIP.
    float width = 0.0f;
    float height = 0.0f;

    /// True when the key came from a real recording; an all-zero key never matches
    /// a widget's state.
    bool isValid() const noexcept { return width > 0.0f || height > 0.0f; }

    friend bool operator==(const DisplayListKey&, const DisplayListKey&) = default;
};

/// Immutable sequence of paint instructions for one widget (children excluded).
///
/// Lists are values with a shared payload: copying is cheap, and a recording can
/// be read from the scene builder without locking once handed over. Damage is the
/// conservative area the instructions paint into, in recording space.
class JEWEL_API DisplayList {
public:
    DisplayList() noexcept = default;

    bool empty() const noexcept;
    std::size_t size() const noexcept;
    const PaintCommand& operator[](std::size_t index) const;
    std::span<const PaintCommand> commands() const noexcept;

    /// Union of the draw commands' bounds; an empty rect when nothing was drawn.
    Rect damage() const noexcept;

    /// Inputs this list was recorded from.
    DisplayListKey key() const noexcept;

    /// Draw commands (shapes, text and images) in this list.
    std::size_t drawCount() const noexcept;

    /// Deepest clip/layer nesting the list reached. Always balanced: `finish()`
    /// closes blocks a paint left open.
    std::size_t maxClipDepth() const noexcept;
    std::size_t maxLayerDepth() const noexcept;

private:
    friend class PaintContext;
    friend class detail::PaintAccess;

    std::shared_ptr<const detail::DisplayListData> data_;
};

/// Where a widget's paint calls are recorded.
///
/// Every drawing entry point takes a `Brush`: no signature accepts a raw colour or
/// bitmap, so new brush kinds never change this interface. Coordinates are the
/// recording widget's local DIP space; the framework composes the layout slot,
/// render transform and opacity when the list is played into its parent.
///
/// Recording stops at the widget boundary: children record their own lists and the
/// framework plays them in paint order.
class JEWEL_API PaintContext {
public:
    PaintContext() noexcept;
    /// Detached recorder: the target description is informative, nothing is played
    /// into a window.
    explicit PaintContext(Size targetSize, float dpiScale = 1.0f);
    /// Recording that stamps `key` into the resulting list.
    PaintContext(Size targetSize, float dpiScale, DisplayListKey key);
    ~PaintContext();

    PaintContext(PaintContext&&) noexcept;
    PaintContext& operator=(PaintContext&&) noexcept;
    PaintContext(const PaintContext&) = delete;
    PaintContext& operator=(const PaintContext&) = delete;

    /// Size of the box being painted, in DIP.
    Size targetSize() const noexcept;

    /// Device pixels per DIP for this target.
    float dpiScale() const noexcept;

    // Drawing. Empty shapes and `Brush::none()` fill record nothing.
    void drawShape(const Shape& shape, const Brush& fill);
    void drawShape(const Shape& shape, const Brush& fill, const StrokeStyle& stroke);
    /// Paints `layout`'s glyphs at `origin`. An empty brush falls back to
    /// `TextStyle::foreground` as captured by the layout; when that is empty too
    /// nothing is recorded.
    void drawText(const TextLayout& layout, Point origin, const Brush& brush);
    /// `drawText(layout, origin, layout.foreground())`.
    void drawText(const TextLayout& layout, Point origin);
    /// Equivalent to drawing a rectangle of `destination` with `brush`; the brush
    /// already owns the bitmap, source rectangle and stretch mode.
    void drawImage(const ImageBrush& brush, Rect destination);

    /// Clips everything recorded until the matching `popClip`. Clips nest and
    /// intersect; the AABB intersection is what the renderer scissors with, while
    /// the analytic shape stays available for the SDF clip path (S5.5).
    void pushClip(const Shape& shape);
    void popClip();
    /// Starts a composition group. Opacity and blur apply to the group as a whole,
    /// so overlapping children do not show through each other.
    void pushLayer(float opacity = 1.0f, float blurRadius = 0.0f);
    void popLayer();

    /// Transform in effect for drawing calls.
    Transform2D transform() const noexcept;

    /// Intersection of the clips pushed so far, in recording space; the target
    /// rectangle when nothing was pushed.
    Rect clipBounds() const noexcept;

    std::size_t clipDepth() const noexcept;
    std::size_t layerDepth() const noexcept;

    /// The immutable list recorded so far; the context is empty afterwards.
    /// Unbalanced clips and layers are closed so the list always replays cleanly.
    DisplayList finish();

private:
    std::shared_ptr<detail::PaintRecorder> recorder_;
    friend class detail::PaintAccess;
};

} // namespace jewel
