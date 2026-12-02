#pragma once

// Recording state shared by the paint context, the display list and the scene
// builder. Widgets never see this header: the framework drives the transform
// stack, plays child lists and turns a recording into a scene.

#include <jewel/graphics/box_shape.hpp>
#include <jewel/ui/paint_context.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace jewel::detail {

/// Rectangle as an analytic shape: the form clip bounds and image destinations
/// take when they enter the display list.
inline Shape rectShape(Rect rect) {
    BoxShape box;
    box.size = {rect.x + rect.width, rect.y + rect.height};
    box.edgeInsets = {rect.x, rect.y, 0.0f, 0.0f};
    return static_cast<Shape>(box);
}

/// Union of two rectangles; an empty rectangle is the identity.
inline Rect uniteRects(Rect lhs, Rect rhs) {
    if (!(lhs.width > 0.0f) || !(lhs.height > 0.0f)) {
        return rhs;
    }
    if (!(rhs.width > 0.0f) || !(rhs.height > 0.0f)) {
        return lhs;
    }
    const float left = std::min(lhs.x, rhs.x);
    const float top = std::min(lhs.y, rhs.y);
    const float right = std::max(lhs.right(), rhs.right());
    const float bottom = std::max(lhs.bottom(), rhs.bottom());
    return Rect{left, top, right - left, bottom - top};
}

/// Intersection of two rectangles; a zero extent means nothing is visible, which
/// is the only rectangle an empty input can produce.
inline Rect intersectRects(Rect lhs, Rect rhs) {
    const float left = std::max(lhs.x, rhs.x);
    const float top = std::max(lhs.y, rhs.y);
    const float right = std::min(lhs.right(), rhs.right());
    const float bottom = std::min(lhs.bottom(), rhs.bottom());
    if (right <= left || bottom <= top) {
        return Rect{left, top, 0.0f, 0.0f};
    }
    return Rect{left, top, right - left, bottom - top};
}

inline bool isEmptyRect(Rect rect) noexcept {
    return !(rect.width > 0.0f) || !(rect.height > 0.0f);
}

/// The immutable payload behind a `DisplayList`.
struct DisplayListData {
    std::vector<PaintCommand> commands;
    DisplayListKey key;
    Rect damage{};
    std::size_t drawCount = 0;
    std::size_t maxClipDepth = 0;
    std::size_t maxLayerDepth = 0;
};

/// What a `PaintContext` records into. Kept out of the public header so the
/// container members and the block bookkeeping stay private to the UI module.
struct PaintRecorder {
    Size targetSize{};
    float dpiScale = 1.0f;
    DisplayListKey key;

    std::vector<PaintCommand> commands;
    /// Transform stack; the back is the transform drawing calls use.
    std::vector<Transform2D> transforms{Transform2D::identity()};
    /// AABB of each open clip, in recording space.
    std::vector<Rect> clips;
    /// Open blocks in the order they were pushed, so `finish()` can close them.
    std::vector<PaintCommandKind> blocks;
    std::size_t maxClipDepth = 0;
    std::size_t maxLayerDepth = 0;

    Rect damage{};
    bool hasDamage = false;

    Transform2D transform() const noexcept { return transforms.back(); }

    /// Visible extent of a clip: everything when no clip is open.
    Rect clipBounds() const noexcept {
        if (clips.empty()) {
            return Rect{0.0f, 0.0f, targetSize.width, targetSize.height};
        }
        return clips.back();
    }

    /// `clips` only grows for PushClip, so its size is the clip depth and the
    /// remaining open blocks are layers.
    std::size_t clipDepth() const noexcept { return clips.size(); }

    std::size_t layerDepth() const noexcept { return blocks.size() - clips.size(); }

    void addDamage(Rect rect) {
        rect = intersectRects(rect, clipBounds());
        if (isEmptyRect(rect)) {
            return;
        }
        damage = hasDamage ? uniteRects(damage, rect) : rect;
        hasDamage = true;
    }
};

/// Framework-only hooks. Widgets record through the public drawing entry points;
/// the paint traversal uses these to place a widget's list and to apply the render
/// transform of each visual.
class PaintAccess {
public:
    static void pushTransform(PaintContext& context, const Transform2D& transform);
    static void popTransform(PaintContext& context);

    /// Appends `list` to `context`, composing `transform` and group `opacity` into
    /// the recording. The list's own clips and layers stay balanced inside the
    /// played block.
    static void play(PaintContext& context,
                     const DisplayList& list,
                     const Transform2D& transform,
                     float opacity = 1.0f);
};

} // namespace jewel::detail
