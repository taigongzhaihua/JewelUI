#pragma once

// UI side of the frame pipeline: paints a widget tree (or replays a recorded
// display list) into the immutable SceneSnapshot the render thread consumes.
//
// Internal to jewel_ui: widgets only know PaintContext, the renderer only knows
// render::SceneSnapshot, and this is the seam between them.

#include <jewel/ui/paint_context.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <render/api/scene.hpp>

namespace jewel {

class Widget;

namespace detail {

class GlyphCache;

/// Everything the scene builder needs that does not come from the recording.
struct SceneBuildOptions {
    /// Target size in DIP.
    Size viewport;
    float dpiScale = 1.0f;
    /// Passed through so the backend can drop viewport-derived state.
    std::uint64_t epoch = 0;
    render::ClearColor clearColor{};
    /// When true the damage region lists what the recording touched instead of
    /// the whole target. The frame loop enables it once it repaints incrementally.
    bool incrementalDamage = false;
};

/// What one scene build did, for diagnostics and the tests.
struct PaintStats {
    /// Instructions the display list carried.
    std::size_t commands = 0;
    std::size_t shapes = 0;
    std::size_t strokes = 0;
    std::size_t images = 0;
    std::size_t texts = 0;
    /// Glyph quads that reached the scene.
    std::size_t glyphs = 0;
    std::size_t layers = 0;
    std::size_t clips = 0;
    /// Commands whose brush cannot be painted by the current text pipeline.
    std::size_t droppedPaints = 0;
    /// Commands dropped because the clip removed them entirely.
    std::size_t clippedOut = 0;
};

/// Records paint passes and turns them into scene snapshots. Owns the glyph cache,
/// so text is rasterized while the immutable scene is built, never while a widget
/// paints.
class SceneComposer {
public:
    SceneComposer();
    ~SceneComposer();

    SceneComposer(const SceneComposer&) = delete;
    SceneComposer& operator=(const SceneComposer&) = delete;

    /// Paints `root` and builds the frame. The tree must already be laid out; a
    /// root without bounds produces an empty scene.
    render::SceneSnapshot build(Widget& root, const SceneBuildOptions& options);

    /// Builds from an existing recording. Pure function of the list and `options`,
    /// apart from filling the glyph cache.
    render::SceneSnapshot build(const DisplayList& list, const SceneBuildOptions& options);

    const PaintStats& stats() const noexcept;

    /// Atlas pages the last scene referenced.
    std::size_t atlasPageCount() const noexcept;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace detail
} // namespace jewel
