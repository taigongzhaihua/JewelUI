#include "ui/scene_builder.hpp"

#include <jewel/graphics/acrylic_brush.hpp>
#include <jewel/graphics/blur_brush.hpp>
#include <jewel/graphics/box_shape.hpp>
#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/solid_brush.hpp>
#include <jewel/ui/widget.hpp>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "text/glyph_cache.hpp"
#include "text/text_scene.hpp"
#include "graphics/shape_desc.hpp"
#include "graphics/shape_internal.hpp"
#include "ui/paint_internal.hpp"
#include "ui/widget_internal.hpp"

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

// 任意路径的描边展开（偏移、端点、连接、虚线）不便宜，图标在布局或位移动画中
// 每帧都会重画同一组路径；按几何样式缓存结果，悬停只换画刷颜色时仍可命中。
struct StrokeOutlineEntry {
    Path source;
    float width = 0.0f;
    float offset = 0.0f;
    float miterLimit = 0.0f;
    LineCap cap = LineCap::Butt;
    LineJoin join = LineJoin::Miter;
    DashStyle dash;
    Path outline;
};

struct StrokeOutlineCache {
    std::mutex mutex;
    std::vector<StrokeOutlineEntry> entries;
};

StrokeOutlineCache& strokeOutlineCache() {
    static StrokeOutlineCache cache;
    return cache;
}

Path strokedOutline(const Path& source, const StrokeStyle& style) {
    StrokeOutlineCache& cache = strokeOutlineCache();
    {
        const std::lock_guard lock(cache.mutex);
        for (std::size_t index = 0; index < cache.entries.size(); ++index) {
            const StrokeOutlineEntry& entry = cache.entries[index];
            if (entry.source.hash() != source.hash() || !(entry.source == source) ||
                entry.width != style.width || entry.offset != style.offset ||
                entry.cap != style.cap || entry.join != style.join ||
                entry.miterLimit != style.miterLimit || !(entry.dash == style.dash)) {
                continue;
            }
            Path outline = entry.outline;
            if (index + 1 != cache.entries.size()) {
                StrokeOutlineEntry moved = std::move(cache.entries[index]);
                cache.entries.erase(cache.entries.begin() +
                                    static_cast<std::ptrdiff_t>(index));
                cache.entries.push_back(std::move(moved));
            }
            return outline;
        }
    }
    Path outline = source.stroked(style);
    const std::lock_guard lock(cache.mutex);
    constexpr std::size_t kCapacity = 256;
    if (cache.entries.size() >= kCapacity) {
        cache.entries.erase(cache.entries.begin());
    }
    cache.entries.push_back(StrokeOutlineEntry{source,
                                               style.width,
                                               style.offset,
                                               style.miterLimit,
                                               style.cap,
                                               style.join,
                                               style.dash,
                                               outline});
    return outline;
}

} // namespace

class SceneComposer::Impl {
public:
    Impl() : ownedGlyphs_(std::make_unique<GlyphCache>()), glyphs_(ownedGlyphs_.get()) {}

    explicit Impl(GlyphCache& glyphs) : glyphs_(&glyphs) {}

    render::SceneSnapshot build(const DisplayList& list, const SceneBuildOptions& options) {
        return run(options, list.damage(), [&list, this](const auto& apply, auto& scene) {
            stats_.commands = list.size();
            scene.items.reserve(list.drawCount());
            for (const PaintCommand& command : list.commands()) {
                apply(command);
            }
        });
    }

    // 解释一棵控件树
    //
    // 每条指令都在遍历时直接并进场景，不再先录成一份扁平显示列表；没变过的子树
    // 可以从 `segments_` 里整段拼接，连遍历都省掉。
    render::SceneSnapshot buildTree(Widget& root, const SceneBuildOptions& options) {
        return run(options, Rect{}, [this, &root, &options](const auto& apply, auto& scene) {
            // 控件树路径按指令累计脏区；扁平路径已经有整份列表的脏区，不再逐条加。
            trackDamage_ = options.incrementalDamage;
            // 换根或从全量切到增量时，旧片段不能提供可靠的像素范围。
            if (lastRoot_ != nullptr && (lastRoot_ != &root || (trackDamage_ && !hadDamage_))) {
                segments_.clear();
                scene.damage.entireTarget = true;
            }
            lastRoot_ = &root;
            hadDamage_ = trackDamage_;
            // 根不可见时 visitPaint 不会进入 beginSubtree，旧内容仍须清除；
            // 再次显示时也不能直接复用被清除前的片段。
            if (trackDamage_ && (!root.isVisible() || !(root.opacity() > 0.0f))) {
                scene.damage.clear();
                segments_.clear();
                return;
            }
            TreeVisitor<std::decay_t<decltype(apply)>> visitor(*this, apply, scene);
            WidgetAccess::visitPaint(root, visitor);
            stats_.commands = visitor.commands();
            pruneSegments();
            // 下一帧按这一帧的规模预留：拼接与逐条追加都往同一个数组里放。
            itemHint_ = scene.items.size();
            glyphHint_ = scene.glyphs.size();
        });
    }

    template <typename Source>
    render::SceneSnapshot run(const SceneBuildOptions& options, Rect damage, Source&& source) {
        stats_ = PaintStats{};
        pageIds_.clear();
        pageOrder_.clear();
        openSegments_.clear();
        mergeTextRuns_ = true;
        // 帧号由共享图集自己推进：多窗口共用一份时，各数各的会让 LRU 判断失真。
        frame_ = glyphs_->tickFrame();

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
            scene.damage.add(damage);
        } else {
            scene.damage.entireTarget = true;
            scene.damage.bounds = Rect{0.0f, 0.0f, options.viewport.width, options.viewport.height};
        }
        trackDamage_ = false;

        // 画刷（`BlurBrush`/`AcrylicBrush`）会额外引入隐式合成组，因此按上限预留，
        // 避免每帧为图层数组反复扩容。
        scene.layers.reserve(kMaxSceneLayers);
        scene.glyphs.reserve(glyphHint_ + 2);
        // 条目数按上一帧的量预留：拼接与逐条追加都会往同一个数组里放，按需增长会
        // 反复重搬整个数组。
        scene.items.reserve(itemHint_ + itemHint_ / 8 + 8);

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
        // 上一条指令是否为可合并的纯色填充；紧随其后的边框会与它合成一次绘制，
        // 避免填充与边框各自在圆角抗锯齿边缘叠一次覆盖率而发白。
        bool mergeableFill = false;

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

        const auto apply = [&](const PaintCommand& command) {
            // 增量重绘要的是"这一帧画到了哪里"：只有真正绘制内容的指令才产生脏区，
            // 并要落在当前裁剪之内。
            if (trackDamage_) {
                Rect touched = PaintAccess::commandBounds(command);
                if (!clips.empty()) {
                    touched = touched.intersected(clips.back());
                }
                paintOpenSegments(touched);
            }
            switch (command.kind) {
            case PaintCommandKind::PushClip: {
                mergeableFill = false;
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
                mergeableFill = false;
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
                mergeableFill = false;
                openLayer(command.opacity, command.blurRadius, 0.0f, currentClip(),
                          currentClipShape());
                break;
            }
            case PaintCommandKind::PopLayer: {
                mergeableFill = false;
                closeLayer();
                break;
            }
            case PaintCommandKind::Shape: {
                mergeableFill = false;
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
                    scene.items.push_back(std::move(fill));
                    ++stats_.shapes;
                    // 只合并不透明纯色底填充：半透明状态层叠在底填充之上，直接并进
                    // 边框会改变它与下层内容的合成关系（也会把状态层从场景里抹掉）。
                    const SolidBrush* solid = base.brush.asSolid();
                    mergeableFill = !command.stroked && solid != nullptr &&
                                    solid->color.a >= 1.0f && base.brush.opacity() >= 1.0f;
                }
                if (command.stroked) {
                    render::ShapeItem stroke = base;
                    stroke.brush = Brush::none();
                    stroke.paint = render::ShapePaint::Stroke;
                    stroke.stroke = command.stroke;
                    // 只有"真的在裁剪"才需要几何求交，也只有解析形状才留得住解析描边：
                    // `clipShapes` 里为空的条目是"只收紧剪刀矩形"的裁剪（`clipToBounds()`
                    // 与滚动视口都是这一种），矩形裁剪由条目自带的 `clip` 完成。以前这里
                    // 只看容器非空，于是所有带裁剪的描边都被展开成填充再和空形状"求交"——
                    // 白算一遍，还把解析距离场的一次抗锯齿换成了烘出来的贴图：圆环的弧因此
                    // 又慢又毛（每帧重做展平与布尔，边缘还在抖）。
                    const bool shapeClipping =
                        std::any_of(clipShapes.begin(), clipShapes.end(),
                                    [](const Shape& clip) { return !clip.isEmpty(); });
                    const RenderableShapeKind kind = describeShape(base.shape).kind;
                    if (shapeClipping || kind == RenderableShapeKind::Path ||
                        kind == RenderableShapeKind::Unsupported) {
                        // 描边轮廓与裁剪求交：中心线求交会把线宽拦腰切断，因此先把
                        // 描边展开成填充，再当填充绘制；路径没有闭式距离，只能这么画。
                        const Path outline =
                            strokedOutline(base.shape.toPath(), command.stroke);
                        stroke.shape = shapeClipping
                                           ? clippedShape(static_cast<Shape>(outline),
                                                          base.transform, clipShapes)
                                           : static_cast<Shape>(outline);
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
                const bool mergeWithFill = mergeableFill;
                mergeableFill = false;
                if (clippedOut() || layerOpacity <= 0.0f) {
                    ++stats_.clippedOut;
                    break;
                }
                render::ShapeItem item = shapeItem(command, currentClip(), foldedOpacity);
                item.brush = Brush::none();
                item.paint = render::ShapePaint::Border;
                item.border = command.border;
                if (mergeWithFill && scene.items.tailMutable()) {
                    render::ShapeItem& fill = scene.items.tailBack();
                    const bool sameShape =
                        jewel::detail::ShapeAccess::get(fill.shape) ==
                        jewel::detail::ShapeAccess::get(item.shape);
                    if (fill.paint == render::ShapePaint::Fill &&
                        fill.brush.asSolid() != nullptr && sameShape &&
                        fill.opacity == item.opacity && fill.clip == item.clip &&
                        fill.transform == item.transform) {
                        fill.paint = render::ShapePaint::Border;
                        fill.border = command.border;
                        ++stats_.borders;
                        break;
                    }
                }
                scene.items.push_back(std::move(item));
                ++stats_.borders;
                break;
            }
            case PaintCommandKind::Shadow: {
                mergeableFill = false;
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
                mergeableFill = false;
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
                    buildTextRuns(command.text, *glyphs_, command.origin, textOptions);
                if (!text) {
                    ++stats_.droppedPaints;
                    break;
                }
                appendText(scene, *text, command.transform, foldedOpacity, mergeTextRuns_);
                ++stats_.texts;
                stats_.glyphs += text.value().glyphs;
                break;
            }
            }
        };

        source(apply, scene);
        appendAtlasPages(scene);
        return scene;
    }

    const PaintStats& stats() const noexcept { return stats_; }

    std::size_t atlasPageCount() const noexcept { return pageIds_.size(); }

private:
    struct PageVersion {
        std::uint32_t id;
        std::uint64_t version;
    };

    // 一段可整段复用的子树产物
    //
    // 只缓存指令量小的子树：容器整段拼进来虽然更省事，但会让缓存的内存随树深
    // 成倍增长，而容器的遍历本身很便宜（子控件各自命中缓存）。
    struct Segment {
        std::uint64_t id = 0;      // 控件唯一标识，排除地址复用。
        std::uint64_t stamp = 0;   // 产出时的子树变化计数。
        std::uint64_t version = 0; // 自身四个失效通道的累计版本。
        Rect layout{};             // 排列可直接移动控件，不一定改变属性版本。
        std::vector<std::uint64_t> children; // 实际参加绘制的直接子节点，按绘制顺序。
        std::uint64_t visitedFrame = 0; // 最近一次被沿用或被重建的帧号，淘汰时用。
        Rect paintedBounds{};      // 这段子树画到的范围，用于重画旧内容。
        Rect contentBounds{};      // 不按根裁剪收缩的内容范围，用于裁剪变化后重算可见范围。
        Transform2D transform;     // 产出时的累计变换。
        Rect clip{};               // 产出时的有效裁剪。
        bool hasClip = false;      // `clip` 是否有效。
        bool uniformClip = false;  // `clip` 是否有效，且段内所有条目都用这同一个裁剪。
        render::BlockList<render::ShapeItem>::Block items;   // 该子树的形状条目。
        render::BlockList<render::GlyphItem>::Block glyphs;  // 该子树的字形 run。
        // 该子树产出的每条字形运行相对段首条目的绘制位置（画在段内第几个形状条目
        // 之后）：复用片段时整体按拼接点平移，字形仍落在正确的绘制位置。
        std::vector<std::uint32_t> glyphPositions;
        std::vector<PageVersion> pages;  // 只校验 UV 依赖，不保留历史像素。
        PaintStats stats; // 该子树的统计增量。
    };

    // 把一段范围并进所有正在构建的片段
    //
    // 祖先片段要记住整个子树画到了哪里，否则它被重建时算不出旧内容占的像素。
    // 被拼接（复用）的子片段不经过解释器，因此它自己的范围要在拼接时补进来。
    void paintOpenSegments(const Rect& touched) {
        if (!trackDamage_ || touched.isEmpty()) {
            return;
        }
        for (Segment* segment : openSegments_) {
            segment->paintedBounds = segment->paintedBounds.isEmpty()
                                         ? touched
                                         : segment->paintedBounds.united(touched);
        }
    }

    // 缓存条目数上限
    //
    // 控件销毁后这里绝不回头去碰它的指针（那时指针可能已经悬空），条目靠"最久没被
    // 用到就先丢"淘汰。丢掉条目只是让下次多遍历一棵子树，不影响正确性。
    static constexpr std::size_t kMaxSegments = 4096;

    // 超出上限时按最后一次使用的帧号淘汰掉四分之一
    void pruneSegments() {
        if (segments_.size() <= kMaxSegments) {
            return;
        }
        std::vector<std::pair<std::uint64_t, const Widget*>> byAge;
        byAge.reserve(segments_.size());
        for (const auto& entry : segments_) {
            byAge.emplace_back(entry.second.visitedFrame, entry.first);
        }
        std::sort(byAge.begin(), byAge.end());
        const std::size_t keep = kMaxSegments - kMaxSegments / 4;
        for (std::size_t index = 0; index + keep < byAge.size(); ++index) {
            if (byAge[index].second != lastRoot_) {
                segments_.erase(byAge[index].second);
            }
        }
    }

    // 一段子树不超过这么多条条目时才缓存。
    static constexpr std::size_t kMaxSegmentItems = 32;

    static Rect translatedRect(const Rect& rect, float dx, float dy) {
        if (rect.isEmpty()) {
            return rect;
        }
        return Rect{rect.x + dx, rect.y + dy, rect.width, rect.height};
    }

    static Rect inflateRect(const Rect& rect, float padding) {
        if (rect.isEmpty()) {
            return rect;
        }
        return Rect{rect.x - padding,
                    rect.y - padding,
                    rect.width + 2.0f * padding,
                    rect.height + 2.0f * padding};
    }

    static Rect shapeItemBounds(const render::ShapeItem& item) {
        const Rect bounds = item.shape.transformed(item.transform).bounds();
        switch (item.paint) {
        case render::ShapePaint::Stroke:
            return inflateRect(bounds, item.stroke.outerExtent());
        case render::ShapePaint::Border: {
            float widest = 0.0f;
            for (const BorderEdge edge :
                 {BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom, BorderEdge::Left}) {
                widest = (std::max)(widest, item.border.edge(edge).effectiveWidth());
            }
            return inflateRect(bounds, widest * 0.5f);
        }
        case render::ShapePaint::Shadow: {
            const float grow = (std::max)(item.shadow.blurRadius, 0.0f);
            return Rect{bounds.x - grow + item.shadow.offset.x,
                        bounds.y - grow + item.shadow.offset.y,
                        bounds.width + 2.0f * grow,
                        bounds.height + 2.0f * grow};
        }
        case render::ShapePaint::Fill:
            return bounds;
        }
        return bounds;
    }

    static Rect segmentContentBounds(const render::BlockList<render::ShapeItem>::Block& items,
                                     const render::BlockList<render::GlyphItem>::Block& glyphs) {
        Rect bounds{};
        const auto unite = [&bounds](const Rect& part) {
            if (part.isEmpty()) {
                return;
            }
            bounds = bounds.isEmpty() ? part : bounds.united(part);
        };
        if (items != nullptr) {
            for (const render::ShapeItem& item : *items) {
                unite(shapeItemBounds(item));
            }
        }
        if (glyphs != nullptr) {
            for (const render::GlyphItem& run : *glyphs) {
                for (const render::GlyphQuad& quad : run.glyphs) {
                    unite(quad.transform.transformBounds(quad.bounds));
                }
            }
        }
        return bounds;
    }

    void recordPage(PageVersion page) {
        if (pageIds_.insert(page.id).second) {
            pageOrder_.push_back(page.id);
        }
        // 祖先同时包含新录制和复用的字形，保留首次采样的版本以便保守失效。
        for (Segment* segment : openSegments_) {
            if (std::none_of(segment->pages.begin(), segment->pages.end(),
                             [page](PageVersion known) { return known.id == page.id; })) {
                segment->pages.push_back(page);
            }
        }
    }

    void appendSegmentMeta(const Segment& segment, render::SceneSnapshot& scene) {
        (void)scene;
        for (const PageVersion page : segment.pages) {
            recordPage(page);
        }
        const PaintStats& delta = segment.stats;
        stats_.shapes += delta.shapes;
        stats_.strokes += delta.strokes;
        stats_.borders += delta.borders;
        stats_.shadows += delta.shadows;
        stats_.texts += delta.texts;
        stats_.glyphs += delta.glyphs;
        stats_.layers += delta.layers;
        stats_.clips += delta.clips;
        stats_.droppedPaints += delta.droppedPaints;
        stats_.clippedOut += delta.clippedOut;
    }

    // 把一条缓存的子树产物并进当前场景。
    void spliceSegment(Segment& segment, render::SceneSnapshot& scene, float dx, float dy,
                       bool translated, bool overrideClip, const Rect& newClip) {
        if (!translated && !overrideClip) {
            // 块共享：拼接只是把指针挂上去，条目不再逐条复制。
            scene.items.appendBlock(segment.items);
            scene.glyphs.appendBlock(segment.glyphs);
            appendSegmentMeta(segment, scene);
            return;
        }
        auto items = std::make_shared<std::vector<render::ShapeItem>>();
        if (segment.items != nullptr) {
            items->reserve(segment.items->size());
            for (const render::ShapeItem& source : *segment.items) {
                render::ShapeItem item = source;
                if (translated) {
                    item.transform.dx += dx;
                    item.transform.dy += dy;
                }
                if (overrideClip) {
                    item.clip = newClip;
                } else if (translated && item.clip.has_value()) {
                    item.clip->x += dx;
                    item.clip->y += dy;
                }
                items->push_back(std::move(item));
            }
        }
        auto glyphs = std::make_shared<std::vector<render::GlyphItem>>();
        if (segment.glyphs != nullptr) {
            glyphs->reserve(segment.glyphs->size());
            for (const render::GlyphItem& source : *segment.glyphs) {
                render::GlyphItem run = source;
                if (overrideClip) {
                    run.clip = newClip;
                } else if (translated && run.clip.has_value()) {
                    run.clip->x += dx;
                    run.clip->y += dy;
                }
                if (translated) {
                    for (render::GlyphQuad& quad : run.glyphs) {
                        quad.transform.dx += dx;
                        quad.transform.dy += dy;
                    }
                }
                glyphs->push_back(std::move(run));
            }
        }
        scene.items.appendBlock(items);
        scene.glyphs.appendBlock(glyphs);
        segment.items = std::move(items);
        segment.glyphs = std::move(glyphs);
        appendSegmentMeta(segment, scene);
    }

    // 把控件树直接解释成场景的接收者
    //
    // 它维护遍历的变换、裁剪与图层栈（用来判断缓存片段的环境是否仍然一致），
    // 并把每条指令交给解释器；命中缓存的子树整段拼进来，遍历不再深入。
    template <typename Apply>
    class TreeVisitor final : public PaintVisitor {
    public:
        // 绑定解释器与目标场景
        // owner：持有缓存与统计的合成器。
        // apply：逐条指令的解释器。
        // scene：正在构建的场景。
        TreeVisitor(Impl& owner, const Apply& apply, render::SceneSnapshot& scene)
            : owner_(owner), apply_(apply), scene_(scene) {
            // 逐控件单独生成字形 run：缓存按子树切分条目区间，跨控件的合并会让
            // 区间边界落在别人的 run 里。
            owner_.mergeTextRuns_ = false;
        }

        // 已产出的指令数
        // 返回 交给解释器的指令条数。
        std::size_t commands() const noexcept { return commands_; }

        void pushTransform(const Transform2D& localToParent) override {
            transforms_.push_back(current().then(localToParent));
        }

        void popTransform() override {
            if (transforms_.size() > 1) {
                transforms_.pop_back();
            }
        }

        void pushClip(const Shape& shape, bool scissorOnly) override {
            PaintCommand command;
            command.kind = PaintCommandKind::PushClip;
            command.shape = shape;
            command.scissorOnly = scissorOnly;
            command.transform = current();
            apply_(command);
            ++commands_;

            Rect bounds = shape.transformed(current()).bounds();
            if (!clips_.empty()) {
                bounds = bounds.intersected(clips_.back());
            }
            clips_.push_back(bounds);
            clipKinds_.push_back(scissorOnly);
            if (!scissorOnly) {
                ++shapeClipDepth_;
            }
        }

        void popClip() override {
            PaintCommand command;
            command.kind = PaintCommandKind::PopClip;
            command.transform = current();
            apply_(command);
            ++commands_;

            if (!clips_.empty()) {
                clips_.pop_back();
            }
            if (!clipKinds_.empty()) {
                if (!clipKinds_.back()) {
                    --shapeClipDepth_;
                }
                clipKinds_.pop_back();
            }
        }

        void pushLayer(float opacity, float blurRadius) override {
            PaintCommand command;
            command.kind = PaintCommandKind::PushLayer;
            command.opacity = opacity;
            command.blurRadius = blurRadius;
            command.transform = current();
            apply_(command);
            ++commands_;
            ++layerDepth_;
        }

        void popLayer() override {
            PaintCommand command;
            command.kind = PaintCommandKind::PopLayer;
            command.transform = current();
            apply_(command);
            ++commands_;
            if (layerDepth_ > 0) {
                --layerDepth_;
            }
        }

        void play(const DisplayList& list) override {
            for (const PaintCommand& command : list.commands()) {
                const std::size_t glyphsBefore = scene_.glyphs.size();
                PaintCommand copy = command;
                copy.transform = current().then(command.transform);
                apply_(copy);
                ++commands_;
                // 新压进来的字形运行：记下它们画在多少个形状条目之后（相对每层正在
                // 记录的子树起点），供片段复用与渲染压平排序。
                const std::size_t added = scene_.glyphs.size() - glyphsBefore;
                if (added == 0) {
                    continue;
                }
                const std::uint32_t position = static_cast<std::uint32_t>(scene_.items.size());
                for (std::size_t index = 0; index < added; ++index) {
                    for (Frame& frame : frames_) {
                        frame.glyphPositions.push_back(
                            position - static_cast<std::uint32_t>(frame.firstItem));
                    }
                }
            }
        }

        bool reuseSubtree(Widget& widget) override {
            // 与隐藏节点一样不计入父片段的绘制顺序，进出裁剪区时由父片段清除旧范围。
            if (!clips_.empty() && outsideClip(widget)) {
                frames_.back().culledChild = true;
                return true;
            }
            // 复用和重建都会经过这里，隐藏的节点则不会。原位比较并更新顺序，
            // 避免仅为检测子树增删、换序再遍历一遍 children。
            if (owner_.trackDamage_ && !frames_.empty()) {
                Frame& parent = frames_.back();
                auto& children = parent.segment->children;
                const auto id = WidgetAccess::uniqueId(widget);
                const auto index = parent.childCount++;
                if (index == children.size()) {
                    children.push_back(id);
                    parent.changed = true;
                } else if (children[index] != id) {
                    children[index] = id;
                    parent.changed = true;
                }
            }
            // 组不透明度与任意形状裁剪会把上下文折进条目，环境不一致时不能复用。
            if (layerDepth_ != 0 || shapeClipDepth_ != 0) {
                return false;
            }
            const auto found = owner_.segments_.find(&widget);
            if (found == owner_.segments_.end()) {
                return false;
            }
            Segment& segment = found->second;
            if (segment.items == nullptr) {
                return false;
            }
            if (segment.id != WidgetAccess::uniqueId(widget)) {
                return false;
            }
            if (segment.stamp != WidgetAccess::contentStamp(widget)) {
                return false;
            }
            const Rect layout = widget.layoutBounds();
            if (segment.layout.width != layout.width ||
                segment.layout.height != layout.height) {
                return false;
            }
            const Transform2D target = current();
            bool translated = false;
            float dx = 0.0f;
            float dy = 0.0f;
            if (!(segment.transform == target && segment.layout.x == layout.x &&
                  segment.layout.y == layout.y)) {
                if (segment.transform.m11 != target.m11 || segment.transform.m12 != target.m12 ||
                    segment.transform.m21 != target.m21 || segment.transform.m22 != target.m22) {
                    return false;
                }
                const Point oldOrigin =
                    segment.transform.transformPoint(Point{segment.layout.x, segment.layout.y});
                const Point newOrigin = target.transformPoint(Point{layout.x, layout.y});
                dx = newOrigin.x - oldOrigin.x;
                dy = newOrigin.y - oldOrigin.y;
                translated = true;
            }
            if (segment.hasClip != !clips_.empty()) {
                return false;
            }
            bool overrideClip = false;
            Rect newClip{};
            if (segment.hasClip) {
                Rect expected = segment.clip;
                if (translated) {
                    expected.x += dx;
                    expected.y += dy;
                }
                newClip = clips_.back();
                if (!(expected == newClip)) {
                    if (!segment.uniformClip) {
                        return false;
                    }
                    overrideClip = true;
                }
            }
            // 图集页必须还是产出时的版本，否则旧 UV 会采到新像素。
            for (const PageVersion page : segment.pages) {
                const AtlasPage* currentPage = owner_.glyphs_->atlas().page(page.id);
                if (!currentPage || currentPage->version != page.version) {
                    return false;
                }
            }
            const std::uint32_t baseItems = static_cast<std::uint32_t>(scene_.items.size());
            const Rect oldBounds = segment.paintedBounds;
            Rect contentBounds = translated
                                     ? Impl::translatedRect(segment.contentBounds, dx, dy)
                                     : segment.contentBounds;
            Rect newBounds =
                translated ? Impl::translatedRect(oldBounds, dx, dy) : oldBounds;
            if (overrideClip && segment.hasClip) {
                newBounds = !contentBounds.isEmpty() && !newClip.isEmpty()
                                ? contentBounds.intersected(newClip)
                                : Rect{};
            }
            if ((translated || overrideClip) && owner_.trackDamage_) {
                if (!oldBounds.isEmpty()) {
                    scene_.damage.add(oldBounds);
                }
                if (!newBounds.isEmpty() && !(newBounds == oldBounds)) {
                    scene_.damage.add(newBounds);
                }
            }
            owner_.spliceSegment(segment, scene_, dx, dy, translated, overrideClip, newClip);
            if (translated || overrideClip) {
                segment.paintedBounds = newBounds;
                segment.contentBounds = contentBounds;
                segment.transform = target;
                segment.clip = clips_.empty() ? Rect{} : clips_.back();
                segment.layout = layout;
            }
            // 拼接进来的字形保持原来的相对绘制位置：按当前形状条目数整体平移。
            for (const std::uint32_t relative : segment.glyphPositions) {
                const std::uint32_t position = baseItems + relative;
                scene_.glyphPositions.push_back(position);
                for (Frame& frame : frames_) {
                    frame.glyphPositions.push_back(position -
                                                   static_cast<std::uint32_t>(frame.firstItem));
                }
            }
            // 拼接进来的内容同样占着像素：祖先片段的范围要把它算上。
            owner_.paintOpenSegments(segment.paintedBounds);
            segment.visitedFrame = owner_.frame_;
            return true;
        }

        void beginSubtree(Widget& widget) override {
            auto [it, inserted] = owner_.segments_.try_emplace(&widget);
            Segment& segment = it->second;
            const auto id = WidgetAccess::uniqueId(widget);
            const bool missing = inserted || segment.id != id;
            if (owner_.trackDamage_ && missing && !frames_.empty()) {
                // 被淘汰的子片段缺少旧范围，由最近仍有记录的祖先兜底。
                frames_.back().changed = true;
            }
            Frame frame{&widget, &segment, scene_.items.size(), scene_.glyphs.size(), owner_.stats_};
            if (owner_.trackDamage_) {
                // 通道版本只增不减；求和排除仅影响输入和协调的属性变更。
                const auto version = widget.measureVersion() + widget.arrangeVersion() +
                                     widget.paintVersion() + widget.visualVersion();
                frame.previous = segment.paintedBounds;
                frame.changed = missing || segment.version != version ||
                                segment.layout != widget.layoutBounds() ||
                                segment.transform != current() ||
                                segment.hasClip != !clips_.empty() ||
                                (!clips_.empty() && segment.clip != clips_.back());
                segment.version = version;
                segment.layout = widget.layoutBounds();
            }
            segment.paintedBounds = {};
            segment.id = id;
            segment.stamp = 0;
            segment.items = nullptr;
            segment.glyphs = nullptr;
            segment.glyphPositions.clear();
            segment.pages.clear();
            segment.stats = PaintStats{};
            owner_.openSegments_.push_back(&segment);
            frames_.push_back(std::move(frame));
        }

        void endSubtree(Widget& widget) override {
            if (frames_.empty()) {
                return;
            }
            Frame frame = std::move(frames_.back());
            frames_.pop_back();
            if (!owner_.openSegments_.empty()) {
                owner_.openSegments_.pop_back();
            }
            if (frame.widget != &widget) {
                return;
            }
            Segment& segment = *frame.segment;
            // 拼接块需要重建不代表祖先的像素也变了。只有自身或子节点结构变化
            // 才覆盖整个片段；否则由变化的后代各自提交新旧范围。
            if (owner_.trackDamage_) {
                if (frame.changed || frame.childCount != segment.children.size() ||
                    (frame.childCount == 0 && frame.previous != segment.paintedBounds)) {
                    scene_.damage.add(frame.previous);
                    if (segment.paintedBounds != frame.previous) {
                        scene_.damage.add(segment.paintedBounds);
                    }
                }
                segment.children.resize(frame.childCount);
            }
            segment.transform = current();
            segment.hasClip = !clips_.empty();
            segment.clip = clips_.empty() ? Rect{} : clips_.back();
            segment.visitedFrame = owner_.frame_;
            // 段内出现过图层时不能整段拼接：图层的条目区间与下标都记在场景里。
            const bool layered = owner_.stats_.layers != frame.stats.layers;
            // 裁剪把这段内容整个裁掉时不能缓存：片段本身已经缺少真实条目，裁剪恢复后
            // 若整段复用，缺失的图标/文字就永远不会回来。
            // 祖先也缺少被剔除的内容，不能把这一帧的残缺范围用于之后的滚动。
            if (frame.culledChild && !frames_.empty()) {
                frames_.back().culledChild = true;
            }
            const bool clippedOut = frame.culledChild || owner_.stats_.clippedOut != frame.stats.clippedOut;
            const std::size_t itemCount = scene_.items.size() - frame.firstItem;
            if (layered || clippedOut || itemCount > kMaxSegmentItems) {
                // 大树、图层与被裁空的段只保留增量判定所需的元数据，不缓存绘制块。
                if (owner_.trackDamage_) {
                    segment.pages.clear();
                } else {
                    owner_.segments_.erase(&widget);
                }
                return;
            }
            // 这一段正好从可变尾部的起点开始时才能直接冻结（零拷贝）：`sealTail()` 冻结的是
            // **整条尾部**，而尾部里可能还躺着祖先（或上一个兄弟）先画进去的条目。以前用的是
            // `>=`，于是子树一旦从尾部中间开始，祖先的条目也被冻进它的片段——下一帧拼接这块
            // 片段时，祖先的容器会**再画一遍**，压在子树上：图标按钮的悬停蒙版就是这样被自己的
            // 容器盖住的（有子控件的控件才踩到，所以纯按钮看起来正常）。其余情况按区间复制。
            const std::size_t glyphCount = scene_.glyphs.size() - frame.firstGlyph;
            segment.items = itemCount > 0 && frame.firstItem == scene_.items.tailBegin()
                                ? scene_.items.sealTail()
                                : scene_.items.copyRange(frame.firstItem, itemCount);
            segment.glyphs = glyphCount > 0 && frame.firstGlyph == scene_.glyphs.tailBegin()
                                 ? scene_.glyphs.sealTail()
                                 : scene_.glyphs.copyRange(frame.firstGlyph, glyphCount);
            segment.stamp = WidgetAccess::contentStamp(widget);
            segment.stats = difference(owner_.stats_, frame.stats);
            segment.glyphPositions = std::move(frame.glyphPositions);
            bool uniformClip = true;
            if (segment.items != nullptr) {
                if (segment.hasClip) {
                    for (const render::ShapeItem& item : *segment.items) {
                        if (!item.clip.has_value() || !(*item.clip == segment.clip)) {
                            uniformClip = false;
                            break;
                        }
                    }
                } else {
                    for (const render::ShapeItem& item : *segment.items) {
                        if (item.clip.has_value()) {
                            uniformClip = false;
                            break;
                        }
                    }
                }
            }
            if (uniformClip && segment.glyphs != nullptr) {
                if (segment.hasClip) {
                    for (const render::GlyphItem& run : *segment.glyphs) {
                        if (!run.clip.has_value() || !(*run.clip == segment.clip)) {
                            uniformClip = false;
                            break;
                        }
                    }
                } else {
                    for (const render::GlyphItem& run : *segment.glyphs) {
                        if (run.clip.has_value()) {
                            uniformClip = false;
                            break;
                        }
                    }
                }
            }
            segment.uniformClip = uniformClip;
            segment.contentBounds = segment.hasClip && uniformClip
                                        ? segmentContentBounds(segment.items, segment.glyphs)
                                        : segment.paintedBounds;
        }

    private:
        // 一段子树的记录
        struct Frame {
            Widget* widget = nullptr;  // 该子树的根控件。
            Segment* segment = nullptr; // 正在填充的缓存条目。
            std::size_t firstItem = 0;  // 该子树首个形状条目的下标。
            std::size_t firstGlyph = 0; // 该子树首个字形 run 的下标。
            PaintStats stats;           // 进入该子树之前的统计。
            Rect previous{};            // 上一次绘制的子树范围。
            std::size_t childCount = 0; // 本次已访问的直接子节点数。
            bool changed = false;       // 自身或直接子节点结构变化。
            bool culledChild = false;   // 有后代在录制前被裁掉。
            // 子树内每条字形运行相对 `firstItem` 的绘制位置。
            std::vector<std::uint32_t> glyphPositions;
        };

        // 当前累计变换
        // 返回 变换栈顶。
        Transform2D current() const noexcept { return transforms_.back(); }

        bool outsideClip(const Widget& widget) const {
            const Rect clip = clips_.back();
            if (clip.isEmpty()) {
                return true;
            }
            // 布局槽本身不限制子树绘制，只有 visitPaint 实际压栈的矩形才可用于剔除。
            const Rect local = widget.localBounds();
            if (!widget.clipToBounds() || local.isEmpty()) {
                return false;
            }
            const auto transform = current().then(WidgetAccess::paintTransform(widget));
            return transform.transformBounds(local).intersected(clip).isEmpty();
        }

        static PaintStats difference(const PaintStats& after, const PaintStats& before) {
            PaintStats delta;
            delta.shapes = after.shapes - before.shapes;
            delta.strokes = after.strokes - before.strokes;
            delta.borders = after.borders - before.borders;
            delta.shadows = after.shadows - before.shadows;
            delta.texts = after.texts - before.texts;
            delta.glyphs = after.glyphs - before.glyphs;
            delta.layers = after.layers - before.layers;
            delta.clips = after.clips - before.clips;
            delta.droppedPaints = after.droppedPaints - before.droppedPaints;
            delta.clippedOut = after.clippedOut - before.clippedOut;
            return delta;
        }

        Impl& owner_;
        const Apply& apply_;
        render::SceneSnapshot& scene_;
        std::vector<Transform2D> transforms_{Transform2D::identity()};
        std::vector<Rect> clips_;
        std::vector<bool> clipKinds_;
        std::vector<Frame> frames_;
        std::size_t shapeClipDepth_ = 0;
        std::size_t layerDepth_ = 0;
        std::size_t commands_ = 0;
    };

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
                    float opacity,
                    bool mergeWithPrevious) {
        // 这一段文字画在"当前已有多少个形状条目"之后：渲染压平据此把字形批次插进
        // 形状批次之间，后画的形状才能盖住先画的文字。
        const std::uint32_t position = static_cast<std::uint32_t>(scene.items.size());
        for (render::GlyphItem& run : text.items) {
            Rect ink{};
            for (render::GlyphQuad& quad : run.glyphs) {
                quad.transform = quad.transform.then(transform);
                quad.color.a *= opacity;
                if (trackDamage_) {
                    const Rect bounds = quad.transform.transformBounds(quad.bounds);
                    ink = ink.isEmpty() ? bounds : ink.united(bounds);
                }
            }
            // 斜体、重音等字形的实际墨迹可能越出排版盒。
            if (trackDamage_ && !ink.isEmpty()) {
                const Rect touched = run.clip ? ink.intersected(*run.clip) : ink;
                paintOpenSegments(touched);
            }
            if (mergeWithPrevious && scene.glyphs.tailMutable() &&
                !scene.glyphPositions.empty() && scene.glyphPositions.back() == position &&
                sameGlyphRun(scene.glyphs.back(), run.format, run.clip)) {
                // 尾部块是可写的，合并只会改动这一帧自己的 run（位置相同才合并，
                // 否则合并后的 run 会跑到它不该在的绘制位置）。
                std::vector<render::GlyphQuad>& target = scene.glyphs.tailBack().glyphs;
                target.insert(target.end(),
                              std::make_move_iterator(run.glyphs.begin()),
                              std::make_move_iterator(run.glyphs.end()));
            } else {
                scene.glyphs.push_back(std::move(run));
                scene.glyphPositions.push_back(position);
            }
        }
        if (text.glyphs != 0 || text.blankGlyphs != 0) {
            for (const AtlasPage& page : glyphs_->atlas().pages()) {
                recordPage({page.id, page.version});
            }
        }
    }

    // 图集页面由字形 UV 采样，因此必须在本帧所有布局完成光栅化后统一取快照：
    // 遍历途中取副本会漏掉后续产生的字形。
    //
    // 复用片段带来的页 id 也走这条路径：那个片段记录的是它产出时的版本，本帧后段
    // 若又往同一页写进字形，旧快照会把刚写好的像素覆盖掉，新字要等下一次重建
    // （例如光标闪烁）才出现。快照本身很便宜——像素按版本共享，版本没变时只是
    // 复制一个指针。
    void appendAtlasPages(render::SceneSnapshot& scene) {
        scene.atlasPages.reserve(pageOrder_.size());
        for (const std::uint32_t pageId : pageOrder_) {
            if (std::optional<render::AtlasPageSnapshot> snapshot =
                    snapshotAtlasPage(*glyphs_, pageId)) {
                scene.atlasPages.push_back(std::move(*snapshot));
            }
        }
    }

    // 自带图集（只有默认构造的合成器才有）。必须声明在 `glyphs_` 之前：成员按声明顺序
    // 初始化，`glyphs_` 要用它的地址。
    std::unique_ptr<GlyphCache> ownedGlyphs_;
    GlyphCache* glyphs_ = nullptr;
    std::unordered_set<std::uint32_t> pageIds_;
    std::vector<std::uint32_t> pageOrder_;
    // 按控件记录的子树片段
    std::unordered_map<const Widget*, Segment> segments_;
    // 上一帧解释的那棵树的根
    //
    // 换了根就等于换了内容：屏幕上的旧像素要整屏重画，旧条目也不再有用。
    const Widget* lastRoot_ = nullptr;
    bool hadDamage_ = false; // 上一次树构建是否记录了像素范围。
    // 正在填充的片段，按嵌套顺序排列
    //
    // 文本产生的图集页要记进每一层正在填充的片段：祖先片段的字形区间里也含它。
    std::vector<Segment*> openSegments_;
    // 是否把相邻的同类字形 run 合并成一个
    bool mergeTextRuns_ = true;
    // 是否累计脏区
    //
    // 只有增量重绘需要：解释每条指令时多算一次包围矩形，并在片段重建时把旧内容
    // 占据的区域也算进去。
    bool trackDamage_ = false;
    // 上一帧的条目与字形 run 数量
    //
    // 场景数组按它预留容量，逐帧重建因此不会反复重搬已产出的条目。
    std::size_t itemHint_ = 0;
    std::size_t glyphHint_ = 0;
    std::uint64_t frame_ = 0;
    PaintStats stats_;
};

SceneComposer::SceneComposer() : impl_(std::make_unique<Impl>()) {}

SceneComposer::SceneComposer(GlyphCache& glyphs) : impl_(std::make_unique<Impl>(glyphs)) {}

SceneComposer::~SceneComposer() = default;

render::SceneSnapshot SceneComposer::build(Widget& root, const SceneBuildOptions& options) {
    return impl_->buildTree(root, options);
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
