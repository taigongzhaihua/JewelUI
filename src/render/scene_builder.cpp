#include <jewel/graphics/gradient_brush.hpp>
#include <jewel/graphics/solid_brush.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <render/api/scene_builder.hpp>
#include <vector>

#include "graphics/sdf.hpp"
#include "graphics/shape_desc.hpp"
#include "graphics/stroke_metrics.hpp"
#include "render/api/image_sampling.hpp"
#include "render/path_sdf.hpp"

namespace jewel::render {

namespace {

// // 四边形在形状周围额外增加的设备像素边缘，避免抗锯齿边缘被几何裁剪。
constexpr float kAaPaddingPixels = 2.0f;

// // 距离场贴图在包围盒之外额外覆盖的 DIP：抗锯齿与贴图插值都在这个范围内完成。
constexpr float kPathSdfPaddingDip = 2.0f;
// 路径距离场每个设备像素按 2×2 纹素烘焙（超大路径受 512 纹素上限钳制）：小图标里
// 1～2 像素宽的描边如果只有一纹素一个像素，双线性采样后的距离会把边缘糊成两像素过渡。
constexpr float kPathSdfTexelsPerPixel = 2.0f;

// // 让未使用的多边形半平面不参与片元着色器中的最大值计算。
constexpr float kUnusedEdgeOffset = 1e20f;

// // 与 shaders/ui.hlsl 共享的实例标志位。
constexpr std::uint32_t kFlagStrokeNonScaling = 1u << 0;
constexpr std::uint32_t kFlagBorderNonScalingTop = 1u << 1;
constexpr std::uint32_t kFlagBorderNonScalingRight = 1u << 2;
constexpr std::uint32_t kFlagBorderNonScalingBottom = 1u << 3;
constexpr std::uint32_t kFlagBorderNonScalingLeft = 1u << 4;
constexpr std::uint32_t kFlagBorderHasFill = 1u << 5;

// // 在钳制 spread 后按 `t` 采样归一化色标。
jewel::Color sampleStops(const std::vector<jewel::GradientStop>& stops, float t) {
    if (stops.empty()) {
        return jewel::Color{};
    }
    if (t <= stops.front().offset) {
        return stops.front().color;
    }
    for (std::size_t index = 1; index < stops.size(); ++index) {
        const jewel::GradientStop& next = stops[index];
        if (t <= next.offset) {
            const jewel::GradientStop& previous = stops[index - 1];
            const float span = next.offset - previous.offset;
            const float amount = span > 1e-6f ? (t - previous.offset) / span : 1.0f;
            return jewel::Color{
                previous.color.r + (next.color.r - previous.color.r) * amount,
                previous.color.g + (next.color.g - previous.color.g) * amount,
                previous.color.b + (next.color.b - previous.color.b) * amount,
                previous.color.a + (next.color.a - previous.color.a) * amount,
            };
        }
    }
    return stops.back().color;
}

// // 填充四个色标槽；短梯度保持精确，长梯度重采样。返回活动槽数。
std::uint32_t fillStops(const std::vector<jewel::GradientStop>& stops, InstanceData& instance) {
    const auto write = [&instance](std::uint32_t slot, float offset, const jewel::Color& color) {
        instance.stopOffsets[slot] = offset;
        instance.stopColors[slot][0] = color.r;
        instance.stopColors[slot][1] = color.g;
        instance.stopColors[slot][2] = color.b;
        instance.stopColors[slot][3] = color.a;
    };

    if (stops.empty()) {
        write(0, 0.0f, jewel::Color{});
        return 1;
    }
    if (stops.size() <= kMaxGradientStops) {
        for (std::size_t index = 0; index < stops.size(); ++index) {
            write(static_cast<std::uint32_t>(index), stops[index].offset, stops[index].color);
        }
        return static_cast<std::uint32_t>(stops.size());
    }
    for (std::uint32_t slot = 0; slot < kMaxGradientStops; ++slot) {
        const float t = static_cast<float>(slot) / static_cast<float>(kMaxGradientStops - 1);
        write(slot, t, sampleStops(stops, t));
    }
    return kMaxGradientStops;
}

void writeColor(float (&target)[4], const jewel::Color& color) {
    target[0] = color.r;
    target[1] = color.g;
    target[2] = color.b;
    target[3] = color.a;
}

void clearEdges(InstanceData& instance) {
    for (std::uint32_t index = 0; index < kMaxPolygonEdges; ++index) {
        instance.edges[index][0] = 0.0f;
        instance.edges[index][1] = 0.0f;
        instance.edges[index][2] = kUnusedEdgeOffset;
        instance.edges[index][3] = 0.0f;
        instance.edgeStarts[index] = 0.0f;
    }
    instance.metrics[0] = 0.0f;
}

// // 凸多边形的半平面、切点原点与累计弧长。
// //
// // 顶点按顺时针重排（y 向下），使片元着色器沿单一方向遍历轮廓，虚线保持连续。
void fillPolygon(const std::vector<jewel::Point>& points, InstanceData& instance) {
    clearEdges(instance);
    if (points.size() < 3) {
        return;
    }

    std::vector<jewel::Point> ordered(
        points.begin(),
        points.begin() +
            static_cast<std::ptrdiff_t>(std::min<std::size_t>(points.size(), kMaxPolygonEdges)));
    float twiceArea = 0.0f;
    for (std::size_t index = 0; index < ordered.size(); ++index) {
        const jewel::Point& from = ordered[index];
        const jewel::Point& to = ordered[(index + 1) % ordered.size()];
        twiceArea += from.x * to.y - to.x * from.y;
    }
    if (twiceArea < 0.0f) {
        std::reverse(ordered.begin(), ordered.end());
    }

    jewel::Point centroid{};
    for (const jewel::Point& point : ordered) {
        centroid.x += point.x;
        centroid.y += point.y;
    }
    centroid.x /= static_cast<float>(ordered.size());
    centroid.y /= static_cast<float>(ordered.size());

    float start = 0.0f;
    for (std::size_t index = 0; index < ordered.size(); ++index) {
        const jewel::Point& from = ordered[index];
        const jewel::Point& to = ordered[(index + 1) % ordered.size()];
        const float dx = to.x - from.x;
        const float dy = to.y - from.y;
        const float length = std::sqrt(dx * dx + dy * dy);
        instance.edgeStarts[index] = start;
        if (length <= 1e-6f) {
            continue;
        }
        // // 顺时针缠绕使外法线为 (dy, -dx)；质心测试只用于防止面积相互抵消的多边形。
        float nx = dy / length;
        float ny = -dx / length;
        if (nx * (centroid.x - from.x) + ny * (centroid.y - from.y) > 0.0f) {
            nx = -nx;
            ny = -ny;
        }
        const float tx = -ny;
        const float ty = nx;
        instance.edges[index][0] = nx;
        instance.edges[index][1] = ny;
        instance.edges[index][2] = nx * from.x + ny * from.y;
        // // 沿该边切线的弧长参数原点。
        instance.edges[index][3] = tx * from.x + ty * from.y;
        start += length;
    }
    instance.metrics[0] = start;
}

// // 图元轮廓长度，单位局部 DIP。
float outlineLength(jewel::detail::RenderableShapeKind kind,
                    const jewel::detail::ShapeDescription& description) {
    switch (kind) {
    case jewel::detail::RenderableShapeKind::Box:
        return jewel::detail::roundedBoxPerimeter(
            {description.localBounds.width, description.localBounds.height},
            description.radii.topLeft);
    case jewel::detail::RenderableShapeKind::Ellipse:
        return jewel::detail::ellipsePerimeter(
            {description.localBounds.width * 0.5f, description.localBounds.height * 0.5f});
    case jewel::detail::RenderableShapeKind::ConvexPolygon:
        return jewel::detail::polygonPerimeter(description.points);
    default:
        return 0.0f;
    }
}

// // 虚线需要轮廓上有明确定义的弧长。盒形要求四角同半径且无平滑弯曲；距离场贴图
// // 没有弧长信息，因此路径一律按实线处理。
bool dashesSupported(jewel::detail::RenderableShapeKind kind,
                     const jewel::detail::ShapeDescription& description) {
    if (kind == jewel::detail::RenderableShapeKind::Path) {
        return false;
    }
    if (kind != jewel::detail::RenderableShapeKind::Box) {
        return true;
    }
    const jewel::CornerRadii& radii = description.radii;
    const bool equalRadii = radii.topLeft == radii.topRight &&
                            radii.topRight == radii.bottomRight &&
                            radii.bottomRight == radii.bottomLeft;
    const jewel::CornerSmoothing& smoothing = description.smoothing;
    const bool plainCorners = smoothing.topLeft == 0.0f && smoothing.topRight == 0.0f &&
                              smoothing.bottomRight == 0.0f && smoothing.bottomLeft == 0.0f;
    return equalRadii && plainCorners;
}

// // 把虚线模式打包进指定槽位并返回有效段数。0 表示“实线”：段数超出实例布局或
// // 没有虚线。
std::uint32_t packDash(const jewel::DashStyle& dash, float* pattern) {
    const std::vector<float> runs = dash.normalizedPattern();
    if (runs.empty() || runs.size() > kMaxDashRuns) {
        return 0;
    }
    float period = 0.0f;
    for (std::uint32_t index = 0; index < runs.size(); ++index) {
        pattern[index] = runs[index];
        period += runs[index];
    }
    return period > 0.0f ? static_cast<std::uint32_t>(runs.size()) : 0;
}

// // 把图像采样参数逐个搬进实例；着色器只做算术，压平结果因此可以缓存。
void writeImageSampling(const ImageSampling& sampling, InstanceData& instance) {
    for (std::uint32_t index = 0; index < 4; ++index) {
        instance.imageRect[index] = sampling.rect[index];
        instance.imageScale[index] = sampling.scale[index];
        instance.imageBreak[index] = sampling.breaks[index];
        instance.imageSource[index] = sampling.source[index];
        instance.imageTransform[index] = sampling.transform[index];
        instance.imageOffset[index] = sampling.offset[index];
    }
}

} // namespace

std::int32_t pixelCeil(float dip, float dpiScale) noexcept {
    return static_cast<std::int32_t>(std::ceil(dip * dpiScale));
}

std::int32_t pixelFloor(float dip, float dpiScale) noexcept {
    return static_cast<std::int32_t>(std::floor(dip * dpiScale));
}

namespace {

// @brief 按位图身份取或分配一个图像纹理槽
//
// 同一张图在一个槽位空间内只占一个槽；槽位用尽时返回空并计入 `imageOverflow`，
// 调用方据此丢弃该条目。
// @param[in,out] images 槽位表。
// @param[in] bitmap 要查询的位图。
// @param[in,out] stats 压平统计，槽位用尽时累加 `imageOverflow`。
// @return 槽位下标；槽位已满时为空。
std::optional<std::uint32_t> acquireImageSlot(std::vector<Bitmap>& images,
                                              const jewel::Bitmap& bitmap, SceneStats& stats) {
    for (std::uint32_t index = 0; index < images.size(); ++index) {
        if (images[index] == bitmap) {
            return index;
        }
    }
    if (images.size() >= kMaxImageSlots) {
        ++stats.imageOverflow;
        return std::nullopt;
    }
    images.push_back(bitmap);
    return static_cast<std::uint32_t>(images.size() - 1);
}

// @brief 一次形状压平运行的场景上下文
//
// 同一次运行的输出全部从零开始计：实例下标、图像槽与逐条目实例起点都是相对量，
// 调用方拼接时再加基址。同一段条目因此既能直接写进整帧输出，也能写进可缓存的块。
struct FlattenContext {
    float dpiScale = 1.0f;  ///< 每 DIP 的设备像素数。
    jewel::Rect viewport;   ///< 场景空间视口。
    std::int32_t targetRight = 0;  ///< 视口右边的整像素坐标。
    std::int32_t targetBottom = 0; ///< 视口下边的整像素坐标。
    const std::vector<std::uint32_t>* itemLayer = nullptr; ///< 逐条目归属的图层。
    const std::vector<SceneLayer>* layers = nullptr;       ///< 图层表。
};

// @brief 把一段连续条目压平进 `built`
//
// `built` 在这里只作为实例、批次、图像槽与统计的落点：它可以是整帧输出，也可以是
// 一个块自己的输出。`itemLayer` 用绝对下标索引，`itemFirstInstance` 用段内下标。
// @param[in] items 段内首个条目。
// @param[in] count 段内条目数。
// @param[in] firstItemIndex 段内首个条目在整帧条目序列中的下标。
// @param[in] context 场景上下文。
// @param[in,out] layerBounds 按图层下标累计的包围盒，含祖先。
// @param[out] itemFirstInstance 逐条目的实例起点，长度 `count + 1`。
// @param[out] built 实例、批次、图像槽与统计的落点。
void flattenShapes(const ShapeItem* items, std::size_t count, std::size_t firstItemIndex,
                   const FlattenContext& context, std::vector<jewel::Rect>& layerBounds,
                   std::vector<std::uint32_t>& itemFirstInstance, BuiltScene& built) {
    const float dpiScale = context.dpiScale;
    const jewel::Rect& viewport = context.viewport;
    const std::int32_t targetRight = context.targetRight;
    const std::int32_t targetBottom = context.targetBottom;
    const std::vector<std::uint32_t>& itemLayer = *context.itemLayer;
    const std::vector<SceneLayer>& layers = *context.layers;

    // 图像按位图身份去重：同一张图在一个运行内只占一个纹理槽。
    const auto imageSlot = [&built](const jewel::Bitmap& bitmap) {
        return acquireImageSlot(built.images, bitmap, built.stats);
    };

    for (std::size_t offset = 0; offset < count; ++offset) {
        const ShapeItem& item = items[offset];
        const std::size_t itemIndex = firstItemIndex + offset;
        itemFirstInstance[offset] = static_cast<std::uint32_t>(built.instances.size());
        const jewel::detail::ShapeDescription description =
            jewel::detail::describeShape(item.shape);
        if (description.kind == jewel::detail::RenderableShapeKind::Empty ||
            description.kind == jewel::detail::RenderableShapeKind::Unsupported) {
            ++built.stats.dropped;
            continue;
        }

        SdfKind sdfKind = SdfKind::Box;
        switch (description.kind) {
        case jewel::detail::RenderableShapeKind::Box:
            sdfKind = SdfKind::Box;
            break;
        case jewel::detail::RenderableShapeKind::Ellipse:
            sdfKind = SdfKind::Ellipse;
            break;
        case jewel::detail::RenderableShapeKind::ConvexPolygon:
            sdfKind = SdfKind::ConvexPolygon;
            break;
        case jewel::detail::RenderableShapeKind::Path:
            sdfKind = SdfKind::Texture;
            break;
        default:
            ++built.stats.dropped;
            continue;
        }

        // // 先做绘制相关校验：描边或边框自带绘制内容，因此 `item.brush` 为空对它们
        // // 没有意义。
        const jewel::Brush* paint = &item.brush;
        float paintOpacity = item.opacity;
        switch (item.paint) {
        case ShapePaint::Fill:
            if (item.brush.isNone()) {
                ++built.stats.dropped;
                continue;
            }
            paintOpacity *= item.brush.opacity();
            break;
        case ShapePaint::Stroke:
            if (item.stroke.isEmpty()) {
                ++built.stats.dropped;
                continue;
            }
            paint = &item.stroke.brush;
            paintOpacity *= item.stroke.brush.opacity();
            break;
        case ShapePaint::Border:
            if (item.border.isEmpty()) {
                ++built.stats.dropped;
                continue;
            }
            if (sdfKind != SdfKind::Box) {
                // // 边框是盒形轮廓减去内缩盒；椭圆与多边形还需要尚不存在的偏移轮廓。
                ++built.stats.dropped;
                continue;
            }
            if (item.brush.asSolid() == nullptr) {
                paintOpacity *= item.border.opacity;
            }
            break;
        case ShapePaint::Shadow:
            if (item.shadow.isEmpty()) {
                ++built.stats.dropped;
                continue;
            }
            paintOpacity *= item.brush.opacity();
            break;
        }

        const float opacity = std::clamp(paintOpacity, 0.0f, 1.0f);
        if (opacity <= 0.0f) {
            ++built.stats.dropped;
            continue;
        }

        const jewel::Transform2D combined = description.transform.then(item.transform);
        if (!combined.isInvertible()) {
            ++built.stats.dropped;
            continue;
        }

        // // 描边会伸出轮廓，因此裁剪包围盒按线宽的一半在场景空间中扩张。
        float padding = kAaPaddingPixels / dpiScale;
        if (item.paint == ShapePaint::Stroke) {
            padding += item.stroke.outerExtent() * jewel::detail::maxScaleFactor(combined);
        }
        jewel::Rect bounds = combined.transformBounds(description.localBounds);
        bounds = jewel::Rect{bounds.x - padding,
                             bounds.y - padding,
                             bounds.width + 2.0f * padding,
                             bounds.height + 2.0f * padding};
        if (item.paint == ShapePaint::Shadow) {
            // // 阴影可能偏移到形状之外，并按过渡半径向外扩张。
            const float grow = (std::max)(item.shadow.blurRadius, 0.0f) + padding;
            bounds = jewel::Rect{bounds.x - grow + item.shadow.offset.x,
                                 bounds.y - grow + item.shadow.offset.y,
                                 bounds.width + 2.0f * grow,
                                 bounds.height + 2.0f * grow};
        }
        if (!bounds.intersects(viewport)) {
            ++built.stats.dropped;
            continue;
        }

        BatchKey key;
        key.sdfKind = sdfKind;
        key.paint = item.paint;
        key.layer = itemLayer[itemIndex];
        if (item.clip.has_value()) {
            const std::int32_t left = std::max(pixelFloor(item.clip->x, dpiScale), 0);
            const std::int32_t top = std::max(pixelFloor(item.clip->y, dpiScale), 0);
            const std::int32_t right =
                std::min(pixelCeil(item.clip->right(), dpiScale), targetRight);
            const std::int32_t bottom =
                std::min(pixelCeil(item.clip->bottom(), dpiScale), targetBottom);
            if (right <= left || bottom <= top) {
                ++built.stats.dropped;
                continue;
            }
            // // 覆盖整个目标的裁剪没有成本，因此不能打断批次。
            if (left > 0 || top > 0 || right < targetRight || bottom < targetBottom) {
                key.clipped = true;
                key.left = left;
                key.top = top;
                key.right = right;
                key.bottom = bottom;
                ++built.stats.clipped;
            }
        }

        InstanceData instance{};
        instance.localBounds[0] = description.localBounds.x;
        instance.localBounds[1] = description.localBounds.y;
        instance.localBounds[2] = description.localBounds.width;
        instance.localBounds[3] = description.localBounds.height;

        jewel::CornerRadii radii = description.radii;
        if (item.paint == ShapePaint::Border) {
            // // 边框半径默认取形状四角，逐角对应。
            const jewel::CornerRadii& requested = item.border.radii;
            radii.topLeft = requested.topLeft != 0.0f ? requested.topLeft : radii.topLeft;
            radii.topRight = requested.topRight != 0.0f ? requested.topRight : radii.topRight;
            radii.bottomRight =
                requested.bottomRight != 0.0f ? requested.bottomRight : radii.bottomRight;
            radii.bottomLeft =
                requested.bottomLeft != 0.0f ? requested.bottomLeft : radii.bottomLeft;
        }
        instance.radii[0] = radii.topLeft;
        instance.radii[1] = radii.topRight;
        instance.radii[2] = radii.bottomRight;
        instance.radii[3] = radii.bottomLeft;

        instance.smoothing[0] = description.smoothing.topLeft;
        instance.smoothing[1] = description.smoothing.topRight;
        instance.smoothing[2] = description.smoothing.bottomRight;
        instance.smoothing[3] = description.smoothing.bottomLeft;

        instance.transform[0] = combined.m11;
        instance.transform[1] = combined.m12;
        instance.transform[2] = combined.m21;
        instance.transform[3] = combined.m22;
        instance.translation[0] = combined.dx;
        instance.translation[1] = combined.dy;
        instance.translation[2] = opacity;
        instance.translation[3] = 0.0f;
        if (item.paint == ShapePaint::Shadow) {
            // 偏移与过渡半径都以场景 DIP 给出：平移直接相加，半径由片元着色器换算。
            instance.translation[0] += item.shadow.offset.x;
            instance.translation[1] += item.shadow.offset.y;
            instance.stroke[0] = item.shadow.blurRadius;
            // 片元着色器要同时求"平移后的剪影"与"控件自身"两个距离场，偏移因此再记一份。
            instance.stroke[1] = item.shadow.offset.x;
            instance.stroke[2] = item.shadow.offset.y;
        }

        if (sdfKind == SdfKind::ConvexPolygon) {
            fillPolygon(description.points, instance);
        } else {
            clearEdges(instance);
            instance.metrics[0] = outlineLength(description.kind, description);
        }

        // // 任意形状的距离要烘焙成贴图：一个纹素对应一个设备像素，覆盖范围是包围盒
        // // 外扩固定的 DIP。描边在 CPU 侧用 `Path::stroked()` 展开成轮廓——端点、连接
        // // 与虚线都在那里定好，距离场因此始终是纯粹的填充场，着色器不必区分画法。
        if (sdfKind == SdfKind::Texture) {
            const float scale = jewel::detail::maxScaleFactor(combined);
            jewel::Path target = description.path;
            if (item.paint == ShapePaint::Stroke) {
                jewel::StrokeStyle style = item.stroke;
                if (style.scaling == jewel::StrokeScaling::NonScaling) {
                    // 线宽与偏移都以屏幕 DIP 给出：换算成局部长度后再展开。
                    const float scaleFactor = (std::max)(scale, 1e-3f);
                    style.width = style.effectiveWidth() / scaleFactor;
                    style.offset /= scaleFactor;
                }
                target = description.path.stroked(style);
                key.paint = ShapePaint::Fill;
                if (target.isEmpty()) {
                    ++built.stats.dropped;
                    continue;
                }
                // 四边形与裁剪都要跟着轮廓走，描边因此也画得出来。
                instance.localBounds[0] = target.bounds().x;
                instance.localBounds[1] = target.bounds().y;
                instance.localBounds[2] = target.bounds().width;
                instance.localBounds[3] = target.bounds().height;
            } else if (item.paint != ShapePaint::Fill &&
                       item.paint != ShapePaint::Shadow) {
                // 逐边边框需要每边独立的宽度与画刷，任意轮廓暂时只支持填充与描边。
                ++built.stats.dropped;
                continue;
            }
            const float texel = 1.0f / (std::max)(scale * dpiScale * kPathSdfTexelsPerPixel, 1e-3f);
            const std::shared_ptr<const PathSdf> sdf =
                pathSdfFor(target, texel, kPathSdfPaddingDip);
            const std::optional<std::uint32_t> slot =
                sdf != nullptr ? imageSlot(sdf->bitmap) : std::nullopt;
            if (sdf == nullptr || !slot.has_value()) {
                ++built.stats.dropped;
                continue;
            }
            key.imageSlot = *slot;
            instance.sdfRect[0] = sdf->cover.x;
            instance.sdfRect[1] = sdf->cover.y;
            instance.sdfRect[2] = sdf->cover.width;
            instance.sdfRect[3] = sdf->cover.height;
            instance.sdfInfo[0] = sdf->range;
            instance.sdfInfo[1] = texel;
        }

        // // 绘制：边框每条边取一个纯色，其余内容通过材质路径采样画刷。
        if (item.paint == ShapePaint::Border) {
            struct EdgeSource {
                const jewel::EdgeStroke* stroke;
                std::uint32_t flag;
            };

            const SolidBrush* fillBrush = item.brush.asSolid();
            const bool hasFill = fillBrush != nullptr;
            const EdgeSource edges[4] = {
                {&item.border.top, kFlagBorderNonScalingTop},
                {&item.border.right, kFlagBorderNonScalingRight},
                {&item.border.bottom, kFlagBorderNonScalingBottom},
                {&item.border.left, kFlagBorderNonScalingLeft},
            };
            std::uint32_t flags = 0;
            for (std::uint32_t index = 0; index < 4; ++index) {
                const jewel::EdgeStroke& edge = *edges[index].stroke;
                const float width = edge.effectiveWidth();
                instance.borderWidths[index] = width;
                // // 每条边可以有自己的统一不透明度；把它折进颜色，整个边框只需一个实例级
                // // 不透明度。
                jewel::Color color = edge.brush.flatColor().value_or(jewel::Color{});
                color.a *= edge.brush.opacity();
                if (hasFill) {
                    // 与填充合并时实例级不透明度留给整个绘制，边框自身的透明度一并折进颜色。
                    color.a *= item.border.opacity;
                }
                writeColor(instance.borderColors[index], color);
                if (width > 0.0f && edge.scaling == jewel::StrokeScaling::NonScaling) {
                    flags |= edges[index].flag;
                }
                // 每条边的虚线从自己的起点沿自己的长度铺排，因此相位只取决于这条边；
                // 上、下按宽度、左、右按高度拟合整周期。
                const float edgeLength = index % 2 == 0 ? instance.localBounds[2]
                                                        : instance.localBounds[3];
                const jewel::DashStyle dash = edge.dash.adjustedForPerimeter(edgeLength);
                const std::uint32_t runs = packDash(dash, instance.borderDashPattern[index]);
                instance.borderDashInfo[index][0] = static_cast<float>(runs);
                instance.borderDashInfo[index][1] = runs > 0 ? dash.offset : 0.0f;
            }
            if (hasFill) {
                jewel::Color fillColor = fillBrush->color;
                fillColor.a *= item.brush.opacity();
                writeColor(instance.stopColors[0], fillColor);
                flags |= kFlagBorderHasFill;
            }
            instance.stroke[3] = static_cast<float>(flags);
            key.materialKind = MaterialKind::Solid;
        } else {
            jewel::Color solid{1.0f, 1.0f, 1.0f, 1.0f};
            float spread = 0.0f;
            std::uint32_t stopCount = 1;

            switch (paint->type()) {
            case jewel::BrushType::Solid: {
                if (const jewel::SolidBrush* brush = paint->asSolid(); brush != nullptr) {
                    solid = brush->color;
                }
                key.materialKind = MaterialKind::Solid;
                break;
            }
            case jewel::BrushType::Linear: {
                const jewel::LinearGradientBrush* linear = paint->asLinearGradient();
                // // 画刷变换映射梯度空间；若着色器没有逆变换，变换后的画刷退化为第一个
                // // 色标，而不是绘制错误的颜色。
                if (linear == nullptr || linear->transform != jewel::Transform2D::identity()) {
                    solid = paint->flatColor().value_or(jewel::Color{});
                    key.materialKind = MaterialKind::Solid;
                    break;
                }
                stopCount = fillStops(linear->stops, instance);
                spread = static_cast<float>(linear->spread);
                instance.axis[0] = linear->start.x;
                instance.axis[1] = linear->start.y;
                instance.axis[2] = linear->end.x;
                instance.axis[3] = linear->end.y;
                instance.extra[0] = linear->start.x;
                instance.extra[1] = linear->start.y;
                key.materialKind = MaterialKind::Linear;
                break;
            }
            case jewel::BrushType::Radial: {
                const jewel::RadialGradientBrush* radial = paint->asRadialGradient();
                if (radial == nullptr || radial->transform != jewel::Transform2D::identity()) {
                    solid = paint->flatColor().value_or(jewel::Color{});
                    key.materialKind = MaterialKind::Solid;
                    break;
                }
                stopCount = fillStops(radial->stops, instance);
                spread = static_cast<float>(radial->spread);
                instance.axis[0] = radial->center.x;
                instance.axis[1] = radial->center.y;
                instance.axis[2] = radial->radius.width;
                instance.axis[3] = radial->radius.height;
                instance.extra[0] = radial->origin.x;
                instance.extra[1] = radial->origin.y;
                key.materialKind = MaterialKind::Radial;
                break;
            }
            case jewel::BrushType::Image: {
                const jewel::ImageBrush* image = paint->asImage();
                if (image == nullptr) {
                    ++built.stats.dropped;
                    continue;
                }
                // 采样参数全部在压平期算好：拉伸适配、九宫格与源矩形裁剪都依赖
                // 目标尺寸与位图像素尺寸，着色器只做一次换算。
                const std::optional<ImageSampling> sampling =
                    describeImageSampling(*image, description.localBounds);
                const std::optional<std::uint32_t> slot =
                    sampling.has_value() ? imageSlot(image->image) : std::nullopt;
                if (!sampling.has_value() || !slot.has_value()) {
                    ++built.stats.dropped;
                    continue;
                }
                // 色调折进单色槽：图像材质沿用它所在的色标槽，颜色路径因此不变。
                solid = image->tint.flatColor().value_or(jewel::Color{1.0f, 1.0f, 1.0f, 1.0f});
                solid.a *= image->tint.opacity();
                if (sdfKind == SdfKind::Texture) {
                    // 距离场本身就要占一条纹理槽，而实例布局每批只绑定一条：图像画刷
                    // 填任意形状需要第二条纹理，等描边/多纹理批次落地后再支持。
                    ++built.stats.dropped;
                    continue;
                }
                key.materialKind = MaterialKind::Image;
                key.imageSlot = *slot;
                writeImageSampling(*sampling, instance);
                break;
            }
            default:
                // // 扫描与背景画刷需要管线尚未绑定的资源。
                ++built.stats.dropped;
                continue;
            }

            if (key.materialKind == MaterialKind::Solid || key.materialKind == MaterialKind::Image) {
                stopCount = 1;
                spread = 0.0f;
                instance.stopOffsets[0] = 0.0f;
                writeColor(instance.stopColors[0], solid);
            }
            instance.extra[2] = spread;
            instance.extra[3] = static_cast<float>(stopCount);

            // 路径描边已经在 CPU 侧展开成轮廓，实例因此是普通填充，不再携带线宽与虚线。
            if (item.paint == ShapePaint::Stroke && sdfKind != SdfKind::Texture) {
                const jewel::StrokeStyle& style = item.stroke;
                instance.stroke[0] = style.effectiveWidth();
                // 偏移以"DIP，正值外扩"给出；`ScaleWithShape` 时它就是局部长度，
                // `NonScaling` 时片元着色器按像素换算，与线宽同一套口径。
                instance.strokeOffset[0] = style.offset;
                if (style.scaling == jewel::StrokeScaling::NonScaling) {
                    instance.stroke[3] = static_cast<float>(kFlagStrokeNonScaling);
                }
                if (dashesSupported(description.kind, description)) {
                    // // 虚线长度以 DIP 沿轮廓计，因此应先按周长拟合需要闭合的模式。
                    const jewel::DashStyle dash =
                        style.dash.adjustedForPerimeter(instance.metrics[0]);
                    instance.stroke[1] =
                        static_cast<float>(packDash(dash, instance.dashPattern));
                    if (instance.stroke[1] > 0.0f) {
                        instance.stroke[2] = dash.offset;
                    }
                }
            }
        }

        const std::uint32_t instanceIndex = static_cast<std::uint32_t>(built.instances.size());
        built.instances.push_back(instance);
        for (std::uint32_t open = itemLayer[itemIndex]; open != kRootLayerSpan;
             open = layers[open].parent) {
            jewel::Rect& accumulated = layerBounds[open];
            if (accumulated.isEmpty()) {
                accumulated = bounds;
            } else {
                const float left = (std::min)(accumulated.x, bounds.x);
                const float top = (std::min)(accumulated.y, bounds.y);
                const float right = (std::max)(accumulated.right(), bounds.right());
                const float bottom = (std::max)(accumulated.bottom(), bounds.bottom());
                accumulated = jewel::Rect{left, top, right - left, bottom - top};
            }
        }
        ++built.stats.drawn;

        if (!built.batches.empty() && built.batches.back().key == key) {
            ++built.batches.back().instanceCount;
        } else {
            DrawBatch batch;
            batch.key = key;
            batch.firstInstance = instanceIndex;
            batch.instanceCount = 1;
            built.batches.push_back(batch);
        }
    }
    itemFirstInstance[count] = static_cast<std::uint32_t>(built.instances.size());
}

// @brief 一段条目在整帧条目序列中的位置与它的实例起点表
struct RunRecord {
    std::size_t firstItem = 0;                    ///< 段首条目下标。
    std::size_t itemCount = 0;                    ///< 段内条目数。
    std::vector<std::uint32_t> itemFirstInstance; ///< 逐条目的实例起点，整帧绝对下标。
    std::uint32_t instanceBase = 0;               ///< 段首条目的实例下标。
};

// @brief 条目下标之前已经产生的实例数
// @param[in] runs 按条目顺序排列的段。
// @param[in] itemIndex 要查询的条目下标，可等于条目总数。
// @param[in] totalInstances 整帧实例数，作为兜底返回值。
// @return 实例数。
std::uint32_t instancesBefore(const std::vector<RunRecord>& runs, std::size_t itemIndex,
                              std::uint32_t totalInstances) {
    for (const RunRecord& run : runs) {
        if (itemIndex <= run.firstItem) {
            return run.instanceBase;
        }
        if (itemIndex <= run.firstItem + run.itemCount) {
            return run.itemFirstInstance[itemIndex - run.firstItem];
        }
    }
    return totalInstances;
}

// @brief 逐条目归属的图层下标
//
// 内层后写，覆盖外层；不在任何组里的条目留 `kRootLayerSpan`。
// @param[in] scene 场景快照。
// @return 长度等于形状条目数。
std::vector<std::uint32_t> buildItemLayer(const SceneSnapshot& scene) {
    std::vector<std::uint32_t> itemLayer(scene.items.size(), kRootLayerSpan);
    for (std::size_t index = 0; index < scene.layers.size(); ++index) {
        const SceneLayer& layer = scene.layers[index];
        const std::size_t first = std::min<std::size_t>(layer.firstItem, itemLayer.size());
        const std::size_t last = std::min<std::size_t>(first + layer.itemCount, itemLayer.size());
        for (std::size_t item = first; item < last; ++item) {
            itemLayer[item] = static_cast<std::uint32_t>(index);
        }
    }
    return itemLayer;
}

// @brief 图层父链
// @param[in] scene 场景快照。
// @return 逐图层的父层下标，顶层组为 `SceneLayer::kRootLayer`。
std::vector<std::uint32_t> buildLayerParents(const SceneSnapshot& scene) {
    std::vector<std::uint32_t> parents(scene.layers.size(), SceneLayer::kRootLayer);
    for (std::size_t index = 0; index < scene.layers.size(); ++index) {
        parents[index] = scene.layers[index].parent;
    }
    return parents;
}

// @brief 一段图层下标的游程
//
// 图层跨度天然成段，因此一段条目的归属可以用很少的游程描述；拼接缓存块时只要游程
// 逐项相同，块内条目的批次键就仍然有效。
// @param[in] itemLayer 逐条目归属的图层。
// @param[in] first 段首条目下标。
// @param[in] count 段内条目数。
// @return (图层下标, 连续条目数) 列表。
std::vector<std::pair<std::uint32_t, std::uint32_t>> layerRunsOf(
    const std::vector<std::uint32_t>& itemLayer, std::size_t first, std::size_t count) {
    std::vector<std::pair<std::uint32_t, std::uint32_t>> runs;
    const std::size_t end = std::min(first + count, itemLayer.size());
    for (std::size_t index = first; index < end; ++index) {
        const std::uint32_t layer = itemLayer[index];
        if (!runs.empty() && runs.back().first == layer) {
            ++runs.back().second;
        } else {
            runs.emplace_back(layer, 1u);
        }
    }
    return runs;
}

// @brief 游程是否仍然逐项相同
// @param[in] runs 缓存的游程。
// @param[in] itemLayer 本帧逐条目归属的图层。
// @param[in] first 段首条目下标。
// @param[in] count 段内条目数。
// @return 完全相同时为 `true`。
bool layerRunsMatch(const std::vector<std::pair<std::uint32_t, std::uint32_t>>& runs,
                    const std::vector<std::uint32_t>& itemLayer, std::size_t first,
                    std::size_t count) {
    std::size_t index = first;
    for (const auto& [layer, length] : runs) {
        for (std::uint32_t step = 0; step < length; ++step) {
            if (index >= itemLayer.size() || itemLayer[index] != layer) {
                return false;
            }
            ++index;
        }
    }
    return index == first + count || (first + count) > itemLayer.size();
}

// @brief 把批次键引用的局部图像槽换成整帧槽位
// @param[in,out] key 待改写的批次键。
// @param[in] mapping 局部槽到整帧槽的映射。
void remapImageSlot(BatchKey& key, const std::vector<std::uint32_t>& mapping) {
    const bool usesSlot =
        key.kind == DrawKind::Shape &&
        (key.materialKind == MaterialKind::Image || key.sdfKind == SdfKind::Texture);
    if (usesSlot && key.imageSlot < mapping.size()) {
        key.imageSlot = mapping[key.imageSlot];
    }
}

// @brief 把统计累加到整帧统计上
//
// `submitted` 是整帧输入量，只由调用方设置，因此不参与累加。
// @param[in,out] total 整帧统计。
// @param[in] part 一段运行的统计。
void addStats(SceneStats& total, const SceneStats& part) {
    total.drawn += part.drawn;
    total.dropped += part.dropped;
    total.clipped += part.clipped;
    total.glyphs += part.glyphs;
    total.glyphsDropped += part.glyphsDropped;
}

// @brief 把一个矩形的包围盒并入另一个
// @param[in,out] accumulated 待扩张的包围盒，空矩形表示尚未有任何内容。
// @param[in] bounds 要并入的包围盒。
void unionBounds(jewel::Rect& accumulated, const jewel::Rect& bounds) {
    if (bounds.isEmpty()) {
        return;
    }
    if (accumulated.isEmpty()) {
        accumulated = bounds;
        return;
    }
    const float left = (std::min)(accumulated.x, bounds.x);
    const float top = (std::min)(accumulated.y, bounds.y);
    const float right = (std::max)(accumulated.right(), bounds.right());
    const float bottom = (std::max)(accumulated.bottom(), bounds.bottom());
    accumulated = jewel::Rect{left, top, right - left, bottom - top};
}

// @brief 清空输出并保留容量
//
// 实例缓冲跨帧复用，因此清空而不是重新分配。
// @param[out] built 要复用的输出。
void resetSceneOutput(BuiltScene& built) {
    built.instances.clear();
    built.glyphInstances.clear();
    built.batches.clear();
    built.images.clear();
    built.layers.clear();
    built.stats = SceneStats{};
}

// @brief 由场景快照推导压平上下文
// @param[in] scene 场景快照。
// @return 上下文；`itemLayer` 与 `layers` 由调用方补齐。
FlattenContext contextOf(const SceneSnapshot& scene) {
    FlattenContext context;
    const float dpiScale = scene.dpiScale > 0.0f ? scene.dpiScale : 1.0f;
    const jewel::Rect viewport{0.0f, 0.0f, scene.viewport.width, scene.viewport.height};
    context.dpiScale = dpiScale;
    context.viewport = viewport;
    context.targetRight = pixelCeil(viewport.right(), dpiScale);
    context.targetBottom = pixelCeil(viewport.bottom(), dpiScale);
    return context;
}

// @brief 把场景里的形状条目按块顺序全部压平进 `built`
// @param[in] scene 场景快照。
// @param[in] context 压平上下文。
// @param[in,out] layerBounds 按图层下标累计的包围盒。
// @param[out] runs 逐段的实例起点，供图层跨度换算实例区间。
// @param[out] built 输出。
void appendSceneItems(const SceneSnapshot& scene, const FlattenContext& context,
                      std::vector<jewel::Rect>& layerBounds, std::vector<RunRecord>& runs,
                      BuiltScene& built) {
    std::size_t nextItem = 0;
    const auto flattenRange = [&](const ShapeItem* items, std::size_t count) {
        std::vector<std::uint32_t> firstInstances(count + 1, 0);
        RunRecord record;
        record.firstItem = nextItem;
        record.itemCount = count;
        record.instanceBase = static_cast<std::uint32_t>(built.instances.size());
        flattenShapes(items, count, nextItem, context, layerBounds, firstInstances, built);
        record.itemFirstInstance = std::move(firstInstances);
        nextItem += count;
        runs.push_back(std::move(record));
    };
    for (std::size_t index = 0; index < scene.items.frozenBlockCount(); ++index) {
        const std::vector<ShapeItem>& block = *scene.items.frozenBlock(index);
        flattenRange(block.data(), block.size());
    }
    const std::vector<ShapeItem>& tail = scene.items.tail();
    flattenRange(tail.data(), tail.size());
}

// @brief 把一批绘制并进输出；与上一批同键且实例下标连续时合并
// @param[in,out] output 批次列表。
// @param[in] batch 待追加的批次。
void mergeBatch(std::vector<DrawBatch>& output, DrawBatch batch) {
    if (!output.empty() && output.back().key == batch.key &&
        output.back().firstInstance + output.back().instanceCount == batch.firstInstance) {
        output.back().instanceCount += batch.instanceCount;
        return;
    }
    output.push_back(batch);
}

// @brief 追加字形并换算图层跨度
// @param[in] scene 场景快照。
// @param[in] context 压平上下文。
// @param[in] layerBounds 按图层下标累计的包围盒。
// @param[in] runs 形状条目分段的实例起点。
// @param[in,out] built 输出。
void finishScene(const SceneSnapshot& scene, const FlattenContext& context,
                 const std::vector<jewel::Rect>& layerBounds, const std::vector<RunRecord>& runs,
                 BuiltScene& built) {
    const float dpiScale = context.dpiScale;
    const jewel::Rect& viewport = context.viewport;
    const std::int32_t targetRight = context.targetRight;
    const std::int32_t targetBottom = context.targetBottom;

    const std::uint32_t totalInstances = static_cast<std::uint32_t>(built.instances.size());
    // 图层跨度：把条目区间换算成实例区间，并按父链补上嵌套深度。
    built.layers.reserve(scene.layers.size());
    for (std::size_t index = 0; index < scene.layers.size(); ++index) {
        const SceneLayer& layer = scene.layers[index];
        const std::size_t first = std::min<std::size_t>(layer.firstItem, scene.items.size());
        const std::size_t last =
            std::min<std::size_t>(first + layer.itemCount, scene.items.size());
        LayerSpan span;
        span.parent = layer.parent;
        span.opacity = std::clamp(layer.opacity, 0.0f, 1.0f);
        span.blurRadius = (std::max)(layer.blurRadius, 0.0f);
        span.backdropBlurRadius = (std::max)(layer.backdropBlurRadius, 0.0f);
        span.noiseOpacity = std::clamp(layer.noiseOpacity, 0.0f, 1.0f);
        span.luminosity = std::clamp(layer.luminosity, -1.0f, 1.0f);
        span.saturation = (std::max)(layer.saturation, 0.0f);
        span.edge = layer.edge;
        span.firstInstance = instancesBefore(runs, first, totalInstances);
        span.instanceCount = instancesBefore(runs, last, totalInstances) - span.firstInstance;
        span.bounds = layerBounds[index];
        span.clip = layer.clip;
        // 裁剪遮罩：解析成合成器能遮罩的几何。圆角矩形与椭圆用解析距离场，
        // 其余（路径、多边形、布尔结果）烘焙成路径距离场贴图，因此任意形状都能遮。
        if (!layer.clipShape.isEmpty()) {
            const jewel::detail::ShapeDescription description =
                jewel::detail::describeShape(layer.clipShape);
            const Transform2D& transform = description.transform;
            const bool axisAligned =
                std::abs(transform.m12) <= 1e-4f && std::abs(transform.m21) <= 1e-4f;
            const float scaleX = std::abs(transform.m11);
            const float scaleY = std::abs(transform.m22);
            const CornerSmoothing& smoothing = description.smoothing;
            const bool plainCorners =
                smoothing.topLeft == 0.0f && smoothing.topRight == 0.0f &&
                smoothing.bottomRight == 0.0f && smoothing.bottomLeft == 0.0f;
            using jewel::detail::RenderableShapeKind;
            if (description.kind == RenderableShapeKind::Box && axisAligned && plainCorners &&
                std::abs(scaleX - scaleY) <= 1e-4f) {
                const CornerRadii& radii = description.radii;
                span.clipMask = ClipMaskKind::Box;
                span.clipRadii = CornerRadii{radii.topLeft * scaleX, radii.topRight * scaleX,
                                             radii.bottomRight * scaleX,
                                             radii.bottomLeft * scaleX};
            } else if (description.kind == RenderableShapeKind::Ellipse && axisAligned) {
                span.clipMask = ClipMaskKind::Ellipse;
            } else {
                const float texel = 1.0f / (std::max)(dpiScale, 1e-3f);
                const std::shared_ptr<const PathSdf> sdf =
                    pathSdfFor(layer.clipShape.toPath(), texel, ::jewel::render::kPathSdfPaddingDip);
                const std::optional<std::uint32_t> slot =
                    sdf != nullptr
                        ? acquireImageSlot(built.images, sdf->bitmap, built.stats)
                        : std::nullopt;
                if (sdf != nullptr && slot.has_value()) {
                    span.clipMask = ClipMaskKind::Sdf;
                    span.clipMaskSlot = *slot;
                    span.clipMaskCover = sdf->cover;
                    span.clipMaskRange = sdf->range;
                }
            }
        }
        for (std::uint32_t parent = layer.parent;
             parent != SceneLayer::kRootLayer && parent < index;
             parent = scene.layers[parent].parent) {
            ++span.depth;
        }
        built.layers.push_back(span);
    }

    // 形状边界决定批次交错顺序；图层另按字形区间切分，不能把背景文字推到帧末。
    struct GlyphBatchEntry {
        std::uint32_t boundary = 0;
        DrawBatch batch;
    };
    std::vector<GlyphBatchEntry> glyphBatches;
    std::vector<std::uint32_t> glyphOffsets;
    std::vector<jewel::Rect> glyphBounds;
    if (!scene.layers.empty()) {
        glyphOffsets.reserve(scene.glyphs.size() + 1);
        glyphBounds.resize(scene.glyphs.size());
    }
    std::size_t glyphRun = 0;
    for (const GlyphItem& item : scene.glyphs) {
        if (!scene.layers.empty()) {
            glyphOffsets.push_back(static_cast<std::uint32_t>(built.glyphInstances.size()));
        }
        const std::size_t mark = glyphRun < scene.glyphPositions.size()
                                     ? scene.glyphPositions[glyphRun] : scene.items.size();
        const auto boundary = instancesBefore(runs, mark, totalInstances);
        for (const GlyphQuad& quad : item.glyphs) {
            if (quad.bounds.width <= 0.0f || quad.bounds.height <= 0.0f) {
                ++built.stats.glyphsDropped;
                continue;
            }

            BatchKey key;
            key.kind = DrawKind::Glyph;
            key.glyphFormat = item.format;
            if (item.clip.has_value()) {
                const std::int32_t left = std::max(pixelFloor(item.clip->x, dpiScale), 0);
                const std::int32_t top = std::max(pixelFloor(item.clip->y, dpiScale), 0);
                const std::int32_t right =
                    std::min(pixelCeil(item.clip->right(), dpiScale), targetRight);
                const std::int32_t bottom =
                    std::min(pixelCeil(item.clip->bottom(), dpiScale), targetBottom);
                if (right <= left || bottom <= top) {
                    ++built.stats.glyphsDropped;
                    continue;
                }
                if (left > 0 || top > 0 || right < targetRight || bottom < targetBottom) {
                    key.clipped = true;
                    key.left = left;
                    key.top = top;
                    key.right = right;
                    key.bottom = bottom;
                }
            }

            // // 裁剪使用变换后四边形的保守轴对齐包围盒，覆盖旋转、缩放与平移。
            const jewel::Rect bounds = quad.transform.transformBounds(quad.bounds);
            if (!bounds.intersects(viewport)) {
                ++built.stats.glyphsDropped;
                continue;
            }

            if (!scene.layers.empty()) {
                auto& ink = glyphBounds[glyphRun];
                ink = ink.isEmpty() ? bounds : ink.united(bounds);
            }
            GlyphInstance instance{};
            instance.rect[0] = quad.bounds.x;
            instance.rect[1] = quad.bounds.y;
            instance.rect[2] = quad.bounds.width;
            instance.rect[3] = quad.bounds.height;
            instance.uv[0] = quad.uv.x;
            instance.uv[1] = quad.uv.y;
            instance.uv[2] = quad.uv.x + quad.uv.width;
            instance.uv[3] = quad.uv.y + quad.uv.height;
            instance.transform[0] = quad.transform.m11;
            instance.transform[1] = quad.transform.m12;
            instance.transform[2] = quad.transform.m21;
            instance.transform[3] = quad.transform.m22;
            instance.color[0] = quad.color.r;
            instance.color[1] = quad.color.g;
            instance.color[2] = quad.color.b;
            instance.color[3] = quad.color.a;
            instance.translation[0] = quad.transform.dx;
            instance.translation[1] = quad.transform.dy;
            instance.layer = quad.layer;
            instance.flags = static_cast<std::uint32_t>(item.format);

            const std::uint32_t index = static_cast<std::uint32_t>(built.glyphInstances.size());
            built.glyphInstances.push_back(instance);
            ++built.stats.glyphs;

            if (!glyphBatches.empty() && glyphBatches.back().boundary == boundary &&
                glyphBatches.back().batch.key == key) {
                ++glyphBatches.back().batch.instanceCount;
            } else {
                DrawBatch batch;
                batch.key = key;
                batch.firstInstance = index;
                batch.instanceCount = 1;
                glyphBatches.push_back(GlyphBatchEntry{boundary, batch});
            }
        }
        ++glyphRun;
    }

    if (!scene.layers.empty()) {
        glyphOffsets.push_back(static_cast<std::uint32_t>(built.glyphInstances.size()));
        for (std::size_t i = 0; i < scene.layers.size(); ++i) {
            const auto& layer = scene.layers[i];
            auto& span = built.layers[i];
            const auto first = std::min<std::size_t>(layer.firstGlyphRun, glyphRun);
            const auto last = std::min(first + layer.glyphRunCount, glyphRun);
            span.firstGlyph = glyphOffsets[first];
            span.glyphCount = glyphOffsets[last] - span.firstGlyph;
            for (auto run = first; run < last; ++run) {
                const auto& ink = glyphBounds[run];
                if (!ink.isEmpty()) {
                    span.bounds = span.bounds.isEmpty() ? ink : span.bounds.united(ink);
                }
            }
        }
    }
    if (glyphBatches.empty()) {
        return;
    }
    // 把字形批次按边界插进形状批次之间；边界落在某个形状批次中间时把它切成两段。
    std::vector<DrawBatch> shapes = std::move(built.batches);
    built.batches.clear();
    built.batches.reserve(shapes.size() + glyphBatches.size());
    std::size_t glyphCursor = 0;
    std::size_t shapeCursor = 0;
    while (shapeCursor < shapes.size()) {
        const DrawBatch shape = shapes[shapeCursor];
        const std::uint32_t shapeEnd = shape.firstInstance + shape.instanceCount;
        while (glyphCursor < glyphBatches.size() &&
               glyphBatches[glyphCursor].boundary <= shape.firstInstance) {
            mergeBatch(built.batches, glyphBatches[glyphCursor].batch);
            ++glyphCursor;
        }
        if (glyphCursor < glyphBatches.size() && glyphBatches[glyphCursor].boundary < shapeEnd) {
            const std::uint32_t boundary = glyphBatches[glyphCursor].boundary;
            DrawBatch prefix = shape;
            prefix.instanceCount = boundary - shape.firstInstance;
            mergeBatch(built.batches, prefix);
            shapes[shapeCursor].firstInstance = boundary;
            shapes[shapeCursor].instanceCount = shapeEnd - boundary;
            while (glyphCursor < glyphBatches.size() &&
                   glyphBatches[glyphCursor].boundary <= boundary) {
                mergeBatch(built.batches, glyphBatches[glyphCursor].batch);
                ++glyphCursor;
            }
            continue;
        }
        mergeBatch(built.batches, shape);
        ++shapeCursor;
    }
    while (glyphCursor < glyphBatches.size()) {
        mergeBatch(built.batches, glyphBatches[glyphCursor].batch);
        ++glyphCursor;
    }
}

// @brief 把整帧场景一次压平，不做任何跨帧复用
// @param[in] scene 场景快照。
// @param[out] built 输出；调用前的内容被覆盖。
void flattenSceneInline(const SceneSnapshot& scene, BuiltScene& built) {
    resetSceneOutput(built);
    built.stats.submitted = static_cast<std::uint32_t>(scene.items.size() + scene.glyphs.size());

    built.instances.reserve(scene.items.size());
    built.batches.reserve(8);
    std::size_t glyphCount = 0;
    for (const GlyphItem& glyphItem : scene.glyphs) {
        glyphCount += glyphItem.glyphs.size();
    }
    built.glyphInstances.reserve(glyphCount);

    FlattenContext context = contextOf(scene);
    const std::vector<std::uint32_t> itemLayer = buildItemLayer(scene);
    context.itemLayer = &itemLayer;
    context.layers = &scene.layers;
    // 每个组的场景空间包围盒：实例画到哪个组，就并到它以及它的所有祖先里。
    std::vector<jewel::Rect> layerBounds(scene.layers.size());
    std::vector<RunRecord> runs;
    appendSceneItems(scene, context, layerBounds, runs, built);
    finishScene(scene, context, layerBounds, runs, built);
}

// @brief 一个已冻结块的压平结果
//
// 块指针就是内容身份，因此这条记录在块指针不变时可以跨帧复用。
struct FlattenBlock {
    std::shared_ptr<const std::vector<ShapeItem>> block; ///< 缓存键：块的共享身份。
    BuiltScene output;                    ///< 局部输出：实例、批次、图像槽与统计。
    std::vector<jewel::Rect> layerBounds; ///< 按图层下标累计的包围盒，含祖先。
    std::vector<std::uint32_t> itemFirstInstance; ///< 逐条目实例起点，相对本块。
    // @brief 条目归属图层的游程
    //
    // 拼接时游程逐项相同，块内条目的批次键才仍然有效。
    std::vector<std::pair<std::uint32_t, std::uint32_t>> layerRuns;
    std::vector<std::uint32_t> parents; ///< 压平时使用的图层父链。
    std::uint64_t stamp = 0;            ///< 最近一次命中的帧号，用于丢弃最久未用的块。
};

// @brief 缓存满时丢掉较旧的一半块
//
// 按最近使用帧号取中位数切分，保留这一帧刚用到的那批。
// @param[in,out] blocks 缓存块。
void evictOldestBlocks(std::vector<FlattenBlock>& blocks) {
    std::vector<std::uint64_t> stamps;
    stamps.reserve(blocks.size());
    for (const FlattenBlock& block : blocks) {
        stamps.push_back(block.stamp);
    }
    const auto middle = stamps.begin() + static_cast<std::ptrdiff_t>(stamps.size() / 2);
    std::nth_element(stamps.begin(), middle, stamps.end());
    const std::uint64_t cutoff = *middle;
    blocks.erase(std::remove_if(blocks.begin(), blocks.end(),
                                [cutoff](const FlattenBlock& block) {
                                    return block.stamp < cutoff;
                                }),
                 blocks.end());
    if (blocks.size() >= kFlattenCacheMaxBlocks) {
        // 一帧就用掉了全部槽位：缓存本来就装不下这么多块，全丢，避免每帧反复扫描。
        blocks.clear();
    }
}

} // namespace

struct SceneFlattenCache::State {
    std::vector<FlattenBlock> blocks; ///< 保留的块，按最近使用排序无关。
    std::uint64_t stamp = 0;          ///< 帧号，每次 `build()` 递增。
    float dpiScale = 0.0f;            ///< 缓存块压平时使用的 DPI。
    Size viewport;                    ///< 缓存块压平时使用的视口。
    std::vector<std::uint32_t> parents; ///< 缓存块压平时使用的图层父链。
    std::uint32_t reused = 0;           ///< 最近一帧命中的块数。
    std::uint32_t rebuilt = 0;          ///< 最近一帧重压的块数。
};

SceneFlattenCache::SceneFlattenCache() : state_(std::make_unique<State>()) {}

SceneFlattenCache::~SceneFlattenCache() = default;

SceneFlattenCache::SceneFlattenCache(SceneFlattenCache&& other) noexcept = default;

SceneFlattenCache& SceneFlattenCache::operator=(SceneFlattenCache&& other) noexcept = default;

void SceneFlattenCache::clear() {
    state_->blocks.clear();
}

std::uint32_t SceneFlattenCache::reusedBlocks() const noexcept {
    return state_->reused;
}

std::uint32_t SceneFlattenCache::rebuiltBlocks() const noexcept {
    return state_->rebuilt;
}

std::uint32_t SceneFlattenCache::cachedBlocks() const noexcept {
    return static_cast<std::uint32_t>(state_->blocks.size());
}

void SceneFlattenCache::build(const SceneSnapshot& scene, BuiltScene& out) {
    State& state = *state_;
    state.reused = 0;
    state.rebuilt = 0;

    // 同一帧的块都放不下时，顺序扫描会反复淘汰即将访问的块。
    if (scene.items.size() < kFlattenCacheMinItems || scene.items.frozenBlockCount() == 0 ||
        scene.items.frozenBlockCount() > kFlattenCacheMaxBlocks) {
        flattenSceneInline(scene, out);
        return;
    }
    const float dpiScale = scene.dpiScale > 0.0f ? scene.dpiScale : 1.0f;
    const std::vector<std::uint32_t> parents = buildLayerParents(scene);
    // 视口、DPI 或图层父链变了，块里记录的实例包围盒与图层下标全部失效。
    if (state.dpiScale != dpiScale || state.viewport.width != scene.viewport.width ||
        state.viewport.height != scene.viewport.height || state.parents != parents) {
        state.blocks.clear();
        state.dpiScale = dpiScale;
        state.viewport = scene.viewport;
        state.parents = parents;
    }
    ++state.stamp;

    resetSceneOutput(out);
    out.stats.submitted = static_cast<std::uint32_t>(scene.items.size() + scene.glyphs.size());
    out.instances.reserve(scene.items.size());
    out.batches.reserve(8);
    if (!scene.glyphs.empty()) {
        std::size_t glyphCount = 0;
        for (const GlyphItem& glyphItem : scene.glyphs) {
            glyphCount += glyphItem.glyphs.size();
        }
        out.glyphInstances.reserve(glyphCount);
    }

    FlattenContext context = contextOf(scene);
    const std::vector<std::uint32_t> itemLayer = buildItemLayer(scene);
    context.itemLayer = &itemLayer;
    context.layers = &scene.layers;
    std::vector<jewel::Rect> layerBounds(scene.layers.size());
    std::vector<RunRecord> runs;
    std::size_t nextItem = 0;

    for (std::size_t index = 0; index < scene.items.frozenBlockCount(); ++index) {
        const std::shared_ptr<const std::vector<ShapeItem>> block = scene.items.frozenBlock(index);
        const std::size_t count = block->size();
        const std::vector<std::pair<std::uint32_t, std::uint32_t>> layerRuns =
            layerRunsOf(itemLayer, nextItem, count);

        FlattenBlock* entry = nullptr;
        std::size_t stale = state.blocks.size();
        for (std::size_t candidate = 0; candidate < state.blocks.size(); ++candidate) {
            if (state.blocks[candidate].block.get() != block.get()) {
                continue;
            }
            if (layerRunsMatch(state.blocks[candidate].layerRuns, itemLayer, nextItem, count)) {
                entry = &state.blocks[candidate];
                ++state.reused;
            } else {
                // 同一个块这帧换了图层：槽位可以复用，但里面的结果必须重压。
                stale = candidate;
            }
            break;
        }
        if (entry == nullptr) {
            if (stale < state.blocks.size()) {
                entry = &state.blocks[stale];
                resetSceneOutput(entry->output);
            } else {
                if (state.blocks.size() >= kFlattenCacheMaxBlocks) {
                    evictOldestBlocks(state.blocks);
                }
                state.blocks.emplace_back();
                entry = &state.blocks.back();
            }
            entry->block = block;
            entry->layerBounds.assign(scene.layers.size(), jewel::Rect{});
            entry->parents = parents;
            entry->layerRuns = layerRuns;
            entry->itemFirstInstance.assign(count + 1, 0);
            flattenShapes(block->data(), count, nextItem, context, entry->layerBounds,
                          entry->itemFirstInstance, entry->output);
            ++state.rebuilt;
            if (entry->output.stats.imageOverflow > 0) {
                // 槽位空间在块内就溢出了：拼接后的分配顺序会和逐条目压平不同，整帧退回。
                state.blocks.clear();
                flattenSceneInline(scene, out);
                return;
            }
        }
        entry->stamp = state.stamp;

        // 拼接：实例整块搬一次，批次只改下标与图像槽，图像槽按块顺序登记到整帧表。
        std::vector<std::uint32_t> mapping(entry->output.images.size(), 0);
        for (std::size_t slot = 0; slot < entry->output.images.size(); ++slot) {
            const std::optional<std::uint32_t> global =
                acquireImageSlot(out.images, entry->output.images[slot], out.stats);
            mapping[slot] = global.value_or(0);
        }
        RunRecord record;
        record.firstItem = nextItem;
        record.itemCount = count;
        record.instanceBase = static_cast<std::uint32_t>(out.instances.size());
        record.itemFirstInstance = entry->itemFirstInstance;
        const std::uint32_t base = record.instanceBase;
        // 块内起点是相对量，换算成整帧绝对下标后与就地压平一致的语义。
        for (std::uint32_t& start : record.itemFirstInstance) {
            start += base;
        }
        out.instances.insert(out.instances.end(), entry->output.instances.begin(),
                             entry->output.instances.end());
        for (DrawBatch batch : entry->output.batches) {
            remapImageSlot(batch.key, mapping);
            batch.firstInstance += base;
            if (!out.batches.empty() && out.batches.back().key == batch.key) {
                out.batches.back().instanceCount += batch.instanceCount;
            } else {
                out.batches.push_back(batch);
            }
        }
        for (std::size_t layer = 0; layer < layerBounds.size(); ++layer) {
            unionBounds(layerBounds[layer], entry->layerBounds[layer]);
        }
        addStats(out.stats, entry->output.stats);
        nextItem += count;
        runs.push_back(std::move(record));
    }

    // 尾部是可变的：这一帧新录的内容都在这里，只能就地压平。
    const std::vector<ShapeItem>& tail = scene.items.tail();
    std::vector<std::uint32_t> tailStarts(tail.size() + 1, 0);
    RunRecord tailRun;
    tailRun.firstItem = nextItem;
    tailRun.itemCount = tail.size();
    tailRun.instanceBase = static_cast<std::uint32_t>(out.instances.size());
    flattenShapes(tail.data(), tail.size(), nextItem, context, layerBounds, tailStarts, out);
    tailRun.itemFirstInstance = std::move(tailStarts);
    runs.push_back(std::move(tailRun));

    if (out.stats.imageOverflow > 0) {
        state.blocks.clear();
        flattenSceneInline(scene, out);
        return;
    }
    finishScene(scene, context, layerBounds, runs, out);
}

BuiltScene buildScene(const SceneSnapshot& scene) {
    BuiltScene built;
    flattenSceneInline(scene, built);
    return built;
}

} // namespace jewel::render
