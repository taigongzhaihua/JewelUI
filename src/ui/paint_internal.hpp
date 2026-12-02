#pragma once

// Recording state shared by the paint context, the display list and the scene
// builder. Widgets never see this header: the framework drives the transform
// stack, plays child lists and turns a recording into a scene.

#include <jewel/ui/paint_context.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace jewel::detail {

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
        rect = rect.intersected(clipBounds());
        if (rect.isEmpty()) {
            return;
        }
        damage = hasDamage ? damage.united(rect) : rect;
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
