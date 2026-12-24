#include "render/path_sdf.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace jewel::render {

namespace {

// 单个路径距离场的尺寸上限：再大就该提高纹素而不是继续加像素。
constexpr std::int32_t kMaxTexels = 512;

struct Segment {
    Point from;
    Point to;
    float minX = 0.0f;
    float maxX = 0.0f;
    float minY = 0.0f;
    float maxY = 0.0f;
};

std::vector<Segment> collectSegments(const Path& path) {
    std::vector<Segment> segments;
    for (std::size_t contour = 0; contour < path.subpathCount(); ++contour) {
        const std::span<const Point> points = path.subpath(contour);
        for (std::size_t index = 0; index < points.size(); ++index) {
            const Point from = points[index];
            const Point to = points[(index + 1) % points.size()];
            if (from.x == to.x && from.y == to.y) {
                continue;
            }
            segments.push_back(Segment{from, to, std::min(from.x, to.x), std::max(from.x, to.x),
                                       std::min(from.y, to.y), std::max(from.y, to.y)});
        }
    }
    return segments;
}

float segmentDistance(Point point, const Segment& segment) noexcept {
    const float dx = segment.to.x - segment.from.x;
    const float dy = segment.to.y - segment.from.y;
    const float lengthSquared = dx * dx + dy * dy;
    if (!(lengthSquared > 0.0f)) {
        return std::hypot(point.x - segment.from.x, point.y - segment.from.y);
    }
    const float t = std::clamp(
        ((point.x - segment.from.x) * dx + (point.y - segment.from.y) * dy) / lengthSquared, 0.0f,
        1.0f);
    return std::hypot(point.x - (segment.from.x + t * dx), point.y - (segment.from.y + t * dy));
}

// 一根扫描线与所有边的交点，按 x 排序；同时带上方向，用来按填充规则判断内外。
struct Crossing {
    float x = 0.0f;
    int direction = 0;
};

void crossingsAt(const std::vector<Segment>& segments, float y, std::vector<Crossing>& crossings) {
    crossings.clear();
    for (const Segment& segment : segments) {
        const Point& a = segment.from;
        const Point& b = segment.to;
        if (a.y == b.y) {
            continue;
        }
        // 半开区间：恰好穿过顶点的扫描线只记一次。
        const bool upward = b.y > a.y;
        if ((upward && !(y >= a.y && y < b.y)) || (!upward && !(y >= b.y && y < a.y))) {
            continue;
        }
        const float t = (y - a.y) / (b.y - a.y);
        crossings.push_back(Crossing{a.x + t * (b.x - a.x), upward ? 1 : -1});
    }
    std::sort(crossings.begin(), crossings.end(),
              [](const Crossing& lhs, const Crossing& rhs) { return lhs.x < rhs.x; });
}

} // namespace

float encodeDistance(float distance, float range) noexcept {
    if (!(range > 0.0f)) {
        return 0.5f;
    }
    // 线性编码：双线性过滤插值的是有符号距离本身，直边在纹素间的重建不会弯曲；
    // 平方根编码虽然靠近边界更细，但插值后距离会被系统性地低估，边缘因此出现
    // 亚像素抖动和波浪状厚度。
    return 0.5f + 0.5f * std::clamp(distance / range, -1.0f, 1.0f);
}

std::shared_ptr<const PathSdf> bakePathSdf(const Path& path, float texelDip, float range) {
    if (path.isEmpty() || !(texelDip > 0.0f) || !(range > 0.0f)) {
        return nullptr;
    }
    const Rect bounds = path.bounds();
    if (!(bounds.width > 0.0f) || !(bounds.height > 0.0f)) {
        return nullptr;
    }
    // 覆盖范围在包围盒外再扩一圈，描绘边与外部近处的距离都有定义。
    const Rect cover{bounds.x - range, bounds.y - range, bounds.width + 2.0f * range,
                     bounds.height + 2.0f * range};
    float texel = std::max(texelDip, 1e-3f);
    const auto texelCount = [](float extent, float step) {
        return static_cast<std::int32_t>(std::ceil(extent / step));
    };
    std::int32_t width = texelCount(cover.width, texel);
    std::int32_t height = texelCount(cover.height, texel);
    if (width > kMaxTexels || height > kMaxTexels) {
        // 尺寸超限时放大纹素，保持覆盖范围不变。
        texel *= std::max(static_cast<float>(width) / static_cast<float>(kMaxTexels),
                          static_cast<float>(height) / static_cast<float>(kMaxTexels));
        width = texelCount(cover.width, texel);
        height = texelCount(cover.height, texel);
    }
    if (width <= 0 || height <= 0) {
        return nullptr;
    }

    const std::vector<Segment> segments = collectSegments(path);
    if (segments.empty()) {
        return nullptr;
    }
    const FillRule rule = path.fillRule();

    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) *
                                     static_cast<std::size_t>(height) * 4u, 255u);
    std::vector<float> centers(static_cast<std::size_t>(width));
    for (std::size_t i = 0; i < centers.size(); ++i) {
        centers[i] = cover.x + (static_cast<float>(i) + 0.5f) * texel;
    }
    std::vector<float> distances(centers.size());
    std::vector<Crossing> crossings;
    crossings.reserve(segments.size());
    for (std::int32_t row = 0; row < height; ++row) {
        const float y = cover.y + (static_cast<float>(row) + 0.5f) * texel;
        crossingsAt(segments, y, crossings);
        std::fill(distances.begin(), distances.end(), range);
        // 范围外的距离均饱和。用纹素中心定位每条边的影响带，避免反算列号的舍入误差。
        for (const Segment& segment : segments) {
            if (y < segment.minY - range || y > segment.maxY + range) {
                continue;
            }
            const auto first = std::lower_bound(centers.begin(), centers.end(), segment.minX - range);
            const auto last = std::upper_bound(first, centers.end(), segment.maxX + range);
            for (auto it = first; it != last; ++it) {
                float& best = distances[static_cast<std::size_t>(it - centers.begin())];
                if (*it < segment.minX - best || *it > segment.maxX + best ||
                    y < segment.minY - best || y > segment.maxY + best) {
                    continue;
                }
                best = std::min(best, segmentDistance(Point{*it, y}, segment));
            }
        }
        // 填充符号仍取决于整行的交点，包括距离已经饱和的内部纹素。
        std::size_t next = 0;
        int winding = 0;
        for (std::size_t column = 0; column < centers.size(); ++column) {
            while (next < crossings.size() && crossings[next].x <= centers[column]) {
                winding += crossings[next++].direction;
            }
            const bool isInside = rule == FillRule::EvenOdd ? next % 2 != 0 : winding != 0;
            const float best = distances[column];
            const float encoded = encodeDistance(isInside ? -best : best, range);
            const auto value =
                static_cast<std::uint8_t>(std::lround(std::clamp(encoded, 0.0f, 1.0f) * 255.0f));
            const std::size_t index =
                (static_cast<std::size_t>(row) * static_cast<std::size_t>(width) +
                 column) * 4u;
            pixels[index + 3u] = value;
        }
    }

    auto sdf = std::make_shared<PathSdf>();
    sdf->bitmap = Bitmap::fromPixels(
        Size{static_cast<float>(width), static_cast<float>(height)}, pixels);
    if (sdf->bitmap.isEmpty()) {
        return nullptr;
    }
    // 纹素数量按 `ceil` 取整后，贴图实际覆盖范围可能比请求的 `cover` 略大；采样端
    // 用真实纹素跨度做归一化，保证距离场与几何严格对齐。
    sdf->cover = Rect{cover.x, cover.y, static_cast<float>(width) * texel,
                      static_cast<float>(height) * texel};
    sdf->range = range;
    return sdf;
}

} // namespace jewel::render
