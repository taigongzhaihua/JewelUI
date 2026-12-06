#include "ui/scene_builder.hpp"

#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/blur_brush.hpp>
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

// 设计 03 §7.2：离屏组最多嵌套八层（每层一张离屏纹理），每帧最多 64 个组
// （每个组三个描述符集，与后端的 `kMaxFrameLayers` 对齐）。
inline constexpr std::size_t kMaxLayerDepth = 8;
inline constexpr std::size_t kMaxSceneLayers = 64;

// `openLayer` 表示"没有打开"的返回值。
inline constexpr std::uint32_t kNoLayer = 0xFFFFFFFFu;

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
        channels_.clear();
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
        // 画刷（`BlurBrush`/`AcrylicBrush`）会额外引入隐式合成组，因此按上限预留，
        // 避免每帧为图层数组反复扩容。
        scene.layers.reserve(kMaxSceneLayers);
        scene.glyphs.reserve(2);

        // 打开中的合成组。`index == kNoLayer` 表示这一层被上限拒绝，它的透明度折进
        // 条目；`foldedOpacity`/`opacityProduct` 记录打开之前的累计值，关闭时恢复。
        struct OpenLayer {
            std::uint32_t index = kNoLayer;
            float foldedOpacity = 1.0f;
            float opacityProduct = 1.0f;
        };

        std::vector<OpenLayer> layers;
        std::vector<Rect> clips;
        // 任意形状裁剪：与 `clips` 平行，保存场景空间中的裁剪形状。填充与描边用它与
        // 几何求交，图层用它生成合成遮罩，绘制与命中因此落在同一片区域；边框仍只
        // 按剪刀矩形近似。
        std::vector<Shape> clipShapes;
        // 条目自身的不透明度：只包含被上限拒绝的组的乘积，正常组由合成器应用。
        float foldedOpacity = 1.0f;
        // 所有打开组的透明度乘积：整组不可见时直接跳过它的条目。
        float layerOpacity = 1.0f;

        const auto currentClip = [&clips]() -> std::optional<Rect> {
            if (clips.empty()) {
                return std::nullopt;
            }
            return clips.back();
        };
        // 最内层的任意形状裁剪：它同时决定图层合成遮罩的几何。
        const auto currentClipShape = [&clipShapes]() -> Shape {
            for (auto shape = clipShapes.rbegin(); shape != clipShapes.rend(); ++shape) {
                if (!shape->isEmpty()) {
                    return *shape;
                }
            }
            return Shape{};
        };
        const auto clippedOut = [&clips] { return !clips.empty() && clips.back().isEmpty(); };
        // 打开一个离屏合成组，返回它在 `scene.layers` 中的下标。超过嵌套深度或每帧总数
        // 上限时返回 `kNoLayer`，调用方把这一层的透明度折进条目。
        const auto openLayer = [&](float opacity, float blurRadius, float backdropBlurRadius,
                                   const std::optional<Rect>& clip, const Shape& clipShape) {
            const float previousFold = foldedOpacity;
            std::uint32_t index = kNoLayer;
            if (layers.size() < kMaxLayerDepth && scene.layers.size() < kMaxSceneLayers) {
                render::SceneLayer layer;
                // 父组是最近的"被接受"的祖先：被拒绝的层不在 `scene.layers` 里。
                for (auto open = layers.rbegin(); open != layers.rend(); ++open) {
                    if (open->index != kNoLayer) {
                        layer.parent = open->index;
                        break;
                    }
                }
                layer.opacity = opacity;
                layer.blurRadius = blurRadius;
                layer.backdropBlurRadius = backdropBlurRadius;
                layer.clip = clip;
                layer.clipShape = clipShape;
                layer.firstItem = static_cast<std::uint32_t>(scene.items.size());
                scene.layers.push_back(layer);
                ++stats_.layers;
                index = static_cast<std::uint32_t>(scene.layers.size() - 1);
            } else {
                foldedOpacity *= opacity;
            }
            layerOpacity *= opacity;
            layers.push_back(OpenLayer{index, previousFold, layerOpacity});
            return index;
        };
        const auto closeLayer = [&] {
            if (layers.empty()) {
                return;
            }
            const OpenLayer top = layers.back();
            layers.pop_back();
            foldedOpacity = top.foldedOpacity;
            layerOpacity = layers.empty() ? 1.0f : layers.back().opacityProduct;
            if (top.index != kNoLayer) {
                render::SceneLayer& layer = scene.layers[top.index];
                layer.itemCount =
                    static_cast<std::uint32_t>(scene.items.size()) - layer.firstItem;
            }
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
                // 超出嵌套深度或每帧总数上限的组由 `openLayer` 把透明度折进条目。
                openLayer(command.opacity, command.blurRadius, 0.0f, currentClip(),
                          currentClipShape());
                break;
            }
            case PaintCommandKind::PopLayer: {
                closeLayer();
                break;
            }
            case PaintCommandKind::Shape: {
                if (clippedOut() || layerOpacity <= 0.0f) {
                    ++stats_.clippedOut;
                    break;
                }
                const render::ShapeItem base = shapeItem(command, currentClip(), foldedOpacity);
                const BlurBrush* blurBrush = command.brush.asBlur();
                const AcrylicBrush* acrylicBrush = command.brush.asAcrylic();
                if (blurBrush != nullptr || acrylicBrush != nullptr) {
                    // 背景模糊画刷：形状本身变成一个背景模糊组——先把身后的内容捕获
                    // 并模糊，再按形状遮罩裁回形状内；亚克力在组内再叠一层 tint。
                    const float backdropRadius =
                        blurBrush != nullptr ? blurBrush->radius : acrylicBrush->blurRadius;
                    const Shape sceneShape = command.shape.transformed(command.transform);
                    std::optional<Rect> region = sceneShape.bounds();
                    if (!clips.empty()) {
                        region = region->intersected(clips.back());
                    }
                    if (region->isEmpty()) {
                        ++stats_.clippedOut;
                        break;
                    }
                    const std::uint32_t backdropLayer =
                        openLayer(1.0f, 0.0f, backdropRadius, region, sceneShape);
                    if (backdropLayer != kNoLayer) {
                        render::SceneLayer& layer = scene.layers[backdropLayer];
                        layer.edge = blurBrush != nullptr ? blurBrush->edge : acrylicBrush->edge;
                        if (acrylicBrush != nullptr) {
                            layer.noiseOpacity = acrylicBrush->noiseOpacity;
                            layer.luminosity = acrylicBrush->luminosity;
                            layer.saturation = acrylicBrush->saturation;
                        }
                    }
                    if (acrylicBrush != nullptr) {
                        // 被上限拒绝时退化成不模糊的 tint，形状不会整个消失。
                        render::ShapeItem tint = base;
                        tint.brush = SolidBrush{acrylicBrush->tint};
                        scene.items.push_back(std::move(tint));
                        ++stats_.shapes;
                    }
                    closeLayer();
                } else if (!command.brush.isNone()) {
                    render::ShapeItem fill = base;
                    if (!clipShapes.empty()) {
                        fill.shape = clippedShape(base.shape, base.transform, clipShapes);
                        if (fill.shape.isEmpty()) {
                            ++stats_.clippedOut;
                            break;
                        }
                    }
                    const auto index = static_cast<std::uint32_t>(scene.items.size());
                    scene.items.push_back(std::move(fill));
                    addChannel(command, index);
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
                render::ShapeItem item = shapeItem(command, currentClip(), foldedOpacity);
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
                render::ShapeItem item = shapeItem(command, currentClip(), foldedOpacity);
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
                appendText(scene, *text, command.transform, foldedOpacity);
                ++stats_.texts;
                stats_.glyphs += text.value().glyphs;
                break;
            }
            }
        }

        appendAtlasPages(scene);
        scene.channels.channels = std::move(channels_);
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
        item.opacity = opacity * command.compositedOpacity.value;
        item.clip = clip;
        return item;
    }

    // 把条目登记的合成不透明度过渡放进通道表；下标是刚发布的那一条。
    void addChannel(const PaintCommand& command, std::uint32_t item) {
        if (!command.compositedOpacity.hasFade()) {
            return;
        }
        render::AnimationChannel channel;
        channel.item = item;
        channel.fade = command.compositedOpacity.fade;
        channels_.push_back(channel);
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
    std::vector<render::AnimationChannel> channels_;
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
