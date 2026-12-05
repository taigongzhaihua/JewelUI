#include "ui/scene_builder.hpp"

#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <iterator>
#include <optional>
#include <unordered_set>
#include <utility>
#include <vector>

#include "text/glyph_cache.hpp"
#include "text/text_scene.hpp"
#include "ui/paint_internal.hpp"

namespace jewel::detail {

namespace {

// 设计 03 §7.2：一次最多合成八个离屏组。
inline constexpr std::size_t kMaxSceneLayers = 8;

// 文本指令可使用的统一颜色。字形管线每个字形携带一个直通 alpha 颜色，因此
// 需要绑定资源的画刷返回“无”而不是错误绘制；`Brush::flatColor` 提供该规则。
std::optional<Color> textColor(const Brush& brush) {
    std::optional<Color> color = brush.flatColor();
    if (!color.has_value()) {
        return std::nullopt;
    }
    color->a *= brush.opacity();
    return color;
}

bool sameGlyphRun(const render::GlyphItem& item,
                  GlyphFormat format,
                  const std::optional<Rect>& clip) {
    return item.format == format && item.clip == clip;
}

} // namespace

class SceneComposer::Impl {
public:
    render::SceneSnapshot build(const DisplayList& list, const SceneBuildOptions& options) {
        stats_ = PaintStats{};
        pageIds_.clear();
        pageOrder_.clear();
        glyphs_.beginFrame(++frame_);

        render::SceneSnapshot scene;
        scene.clearColor = options.clearColor;
        scene.epoch = options.epoch;
        scene.viewport = options.viewport;
        scene.layoutSize = options.viewport;
        scene.dpiScale = options.dpiScale > 0.0f ? options.dpiScale : 1.0f;
        if (options.incrementalDamage) {
            scene.damage.entireTarget = false;
            scene.damage.rects.clear();
            scene.damage.bounds = Rect{};
            scene.damage.add(list.damage());
        } else {
            scene.damage.entireTarget = true;
            scene.damage.bounds = Rect{0.0f, 0.0f, options.viewport.width, options.viewport.height};
        }

        stats_.commands = list.size();
        scene.items.reserve(list.drawCount());
        scene.layers.reserve(list.maxLayerDepth());
        scene.glyphs.reserve(2);

        // Layer state: the index of the open group in `scene.layers` and the
        // opacity product down to it. Until the backend composites layers, the
        // product is folded into every item so the frame still looks right.
        struct OpenLayer {
            std::uint32_t index = 0;
            float opacity = 1.0f;
        };

        std::vector<OpenLayer> layers;
        std::vector<Rect> clips;
        // 任意形状裁剪：与 `clips` 平行，保存场景空间中的裁剪形状。填充与描边用它与
        // 几何求交，绘制与命中因此落在同一片区域；边框仍只按剪刀矩形近似。
        std::vector<Shape> clipShapes;
        float layerOpacity = 1.0f;

        const auto currentClip = [&clips]() -> std::optional<Rect> {
            if (clips.empty()) {
                return std::nullopt;
            }
            return clips.back();
        };
        const auto clippedOut = [&clips] { return !clips.empty() && clips.back().isEmpty(); };
        // 最外层组由后端离屏合成并按组合应用不透明度，因此条目只折进内层组的乘积；
        // 嵌套组仍按条目淡化，直到后端支持嵌套离屏。
        const auto foldedOpacity = [&layers, &layerOpacity]() -> float {
            if (layers.empty()) {
                return 1.0f;
            }
            const float outer = layers.front().opacity;
            return outer > 0.0f ? layerOpacity / outer : 0.0f;
        };

        for (const PaintCommand& command : list.commands()) {
            switch (command.kind) {
            case PaintCommandKind::PushClip: {
                const Shape shape = command.shape.transformed(command.transform);
                Rect rect = shape.bounds();
                if (!clips.empty()) {
                    rect = rect.intersected(clips.back());
                }
                clips.push_back(rect);
                // 只收紧剪刀矩形的裁剪不参与几何求交：矩形已经由 scissor 完成。
                clipShapes.push_back(command.scissorOnly ? Shape{} : shape);
                ++stats_.clips;
                break;
            }
            case PaintCommandKind::PopClip: {
                if (!clips.empty()) {
                    clips.pop_back();
                }
                if (!clipShapes.empty()) {
                    clipShapes.pop_back();
                }
                break;
            }
            case PaintCommandKind::PushLayer: {
                // Design 03 §7.2 caps the offscreen stack at 8; deeper groups are
                // flattened into their parent so the frame still looks right.
                if (layers.size() >= kMaxSceneLayers) {
                    layerOpacity *= command.opacity;
                    break;
                }
                render::SceneLayer layer;
                layer.parent =
                    layers.empty() ? render::SceneLayer::kRootLayer : layers.back().index;
                layer.opacity = command.opacity;
                layer.blurRadius = command.blurRadius;
                layer.clip = currentClip();
                layer.firstItem = static_cast<std::uint32_t>(scene.items.size());
                layerOpacity *= command.opacity;
                scene.layers.push_back(layer);
                layers.push_back(
                    OpenLayer{static_cast<std::uint32_t>(scene.layers.size() - 1), layerOpacity});
                ++stats_.layers;
                break;
            }
            case PaintCommandKind::PopLayer: {
                if (layers.empty()) {
                    break;
                }
                scene.layers[layers.back().index].itemCount =
                    static_cast<std::uint32_t>(scene.items.size()) -
                    scene.layers[layers.back().index].firstItem;
                layers.pop_back();
                layerOpacity = layers.empty() ? 1.0f : layers.back().opacity;
                break;
            }
            case PaintCommandKind::Shape: {
                if (clippedOut() || layerOpacity <= 0.0f) {
                    ++stats_.clippedOut;
                    break;
                }
                const render::ShapeItem base = shapeItem(command, currentClip(), foldedOpacity());
                if (!command.brush.isNone()) {
                    render::ShapeItem fill = base;
                    if (!clipShapes.empty()) {
                        fill.shape = clippedShape(base.shape, base.transform, clipShapes);
                        if (fill.shape.isEmpty()) {
                            ++stats_.clippedOut;
                            break;
                        }
                    }
                    scene.items.push_back(std::move(fill));
                    ++stats_.shapes;
                }
                if (command.stroked) {
                    render::ShapeItem stroke = base;
                    stroke.brush = Brush::none();
                    stroke.paint = render::ShapePaint::Stroke;
                    stroke.stroke = command.stroke;
                    if (!clipShapes.empty()) {
                        // 描边轮廓与裁剪求交：中心线求交会把线宽拦腰切断，因此先把
                        // 描边展开成填充，再当填充绘制。
                        const Path outline = base.shape.toPath().stroked(command.stroke);
                        stroke.shape =
                            clippedShape(static_cast<Shape>(outline), base.transform, clipShapes);
                        stroke.paint = render::ShapePaint::Fill;
                        stroke.brush = command.stroke.brush;
                        if (stroke.shape.isEmpty()) {
                            ++stats_.clippedOut;
                            break;
                        }
                    }
                    scene.items.push_back(std::move(stroke));
                    ++stats_.strokes;
                }
                break;
            }
            case PaintCommandKind::Border: {
                if (clippedOut() || layerOpacity <= 0.0f) {
                    ++stats_.clippedOut;
                    break;
                }
                render::ShapeItem item = shapeItem(command, currentClip(), foldedOpacity());
                item.brush = Brush::none();
                item.paint = render::ShapePaint::Border;
                item.border = command.border;
                scene.items.push_back(std::move(item));
                ++stats_.borders;
                break;
            }
            case PaintCommandKind::Shadow: {
                if (clippedOut() || layerOpacity <= 0.0f) {
                    ++stats_.clippedOut;
                    break;
                }
                // 阴影的颜色折进纯色画刷，几何与裁剪沿用形状本身；过渡半径与偏移随
                // 条目一起交给后端。
                render::ShapeItem item = shapeItem(command, currentClip(), foldedOpacity());
                item.paint = render::ShapePaint::Shadow;
                item.shadow = command.shadow;
                item.brush = SolidBrush{command.shadow.color};
                scene.items.push_back(std::move(item));
                ++stats_.shadows;
                break;
            }
            case PaintCommandKind::Text: {
                if (clippedOut() || layerOpacity <= 0.0f) {
                    ++stats_.clippedOut;
                    break;
                }
                const std::optional<Color> color = textColor(command.brush);
                if (!color.has_value()) {
                    ++stats_.droppedPaints;
                    break;
                }
                TextPaintOptions textOptions;
                textOptions.format = GlyphFormat::Alpha8;
                textOptions.color = *color;
                textOptions.clip = currentClip();
                Result<TextSceneData> text =
                    buildTextScene(command.text, glyphs_, command.origin, textOptions);
                if (!text) {
                    ++stats_.droppedPaints;
                    break;
                }
                appendText(scene, *text, command.transform, foldedOpacity());
                ++stats_.texts;
                stats_.glyphs += text.value().glyphs;
                break;
            }
            }
        }

        appendAtlasPages(scene);
        return scene;
    }

    const PaintStats& stats() const noexcept { return stats_; }

    std::size_t atlasPageCount() const noexcept { return pageIds_.size(); }

private:
    static render::ShapeItem
    shapeItem(const PaintCommand& command, const std::optional<Rect>& clip, float opacity) {
        render::ShapeItem item;
        item.shape = command.shape;
        item.brush = command.brush;
        item.transform = command.transform;
        item.opacity = opacity;
        item.clip = clip;
        return item;
    }

    // 把场景空间的裁剪形状搬进条目自己的空间，再与几何求交。
    //
    // 嵌套裁剪就是连续求交，结果区域与命中测试的 `clip.contains()` 链一致；布尔
    // 结果按形状对缓存，静止的裁剪不会每帧重算。
    static Shape clippedShape(const Shape& shape,
                              const Transform2D& transform,
                              const std::vector<Shape>& clipShapes) {
        const std::optional<Transform2D> inverse = transform.inverse();
        if (!inverse.has_value()) {
            return Shape{};
        }
        Shape clipped = shape;
        for (const Shape& clipShape : clipShapes) {
            if (clipShape.isEmpty()) {
                continue;
            }
            clipped = clipped & clipShape.transformed(*inverse);
            if (clipped.isEmpty()) {
                return clipped;
            }
        }
        return clipped;
    }

    // 把一个文本 run 放入场景：字形变换与指令变换复合，颜色按打开的图层衰减，
    // 并收集图集页面。
    void appendText(render::SceneSnapshot& scene,
                    TextSceneData& text,
                    const Transform2D& transform,
                    float opacity) {
        for (render::GlyphItem& run : text.items) {
            for (render::GlyphQuad& quad : run.glyphs) {
                quad.transform = quad.transform.then(transform);
                quad.color.a *= opacity;
            }
            if (!scene.glyphs.empty() && sameGlyphRun(scene.glyphs.back(), run.format, run.clip)) {
                std::vector<render::GlyphQuad>& target = scene.glyphs.back().glyphs;
                target.insert(target.end(),
                              std::make_move_iterator(run.glyphs.begin()),
                              std::make_move_iterator(run.glyphs.end()));
            } else {
                scene.glyphs.push_back(std::move(run));
            }
        }
        for (render::AtlasPageSnapshot& page : text.pages) {
            if (pageIds_.insert(page.id).second) {
                pageOrder_.push_back(page.id);
            }
        }
    }

    // 图集页面由字形 UV 采样，因此必须在本帧所有布局完成光栅化后统一取快照：
    // 遍历途中取副本会漏掉后续产生的字形。
    void appendAtlasPages(render::SceneSnapshot& scene) {
        scene.atlasPages.reserve(pageOrder_.size());
        for (const std::uint32_t pageId : pageOrder_) {
            if (std::optional<render::AtlasPageSnapshot> snapshot =
                    snapshotAtlasPage(glyphs_, pageId)) {
                scene.atlasPages.push_back(std::move(*snapshot));
            }
        }
    }

    GlyphCache glyphs_;
    std::unordered_set<std::uint32_t> pageIds_;
    std::vector<std::uint32_t> pageOrder_;
    std::uint64_t frame_ = 0;
    PaintStats stats_;
};

SceneComposer::SceneComposer() : impl_(std::make_unique<Impl>()) {}

SceneComposer::~SceneComposer() = default;

render::SceneSnapshot SceneComposer::build(Widget& root, const SceneBuildOptions& options) {
    PaintContext context(options.viewport, options.dpiScale);
    paintWidget(root, context);
    return impl_->build(context.finish(), options);
}

render::SceneSnapshot SceneComposer::build(const DisplayList& list,
                                           const SceneBuildOptions& options) {
    return impl_->build(list, options);
}

const PaintStats& SceneComposer::stats() const noexcept {
    return impl_->stats();
}

std::size_t SceneComposer::atlasPageCount() const noexcept {
    return impl_->atlasPageCount();
}

} // namespace jewel::detail
