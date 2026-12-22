#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/path.hpp>
#include <jewel/graphics/detail/path_builder.hpp>
#include <jewel/graphics/stroke_style.hpp>

#include "graphics/stroke_metrics.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

namespace jewel {


// --- 描边转填充 ------------------------------------------------------------

namespace {

constexpr float kPi = 3.14159265358979323846f;

float vectorLength(Point value) noexcept {
    return std::sqrt(value.x * value.x + value.y * value.y);
}

Point unitVector(Point value) noexcept {
    const float length = vectorLength(value);
    if (!(length > 1e-6f)) {
        return Point{0.0f, 0.0f};
    }
    return Point{value.x / length, value.y / length};
}

// 一侧的偏移点：`side` 取 +1 或 -1，分别对应两个半宽方向。
//
// 外侧遵守连接样式，内侧一律取两条偏移线的交点——内侧的偏移线本身就会相交，插入
// 圆弧或斜切只会在轮廓内部留下假边，让 SDF 烘焙看到并不存在的边界。
void appendSide(std::vector<Point>& target,
                Point vertex,
                Point previousDirection,
                Point nextDirection,
                float side,
                float halfWidth,
                LineJoin join,
                float miterLimit) {
    const Point previousNormal{-previousDirection.y * side, previousDirection.x * side};
    const Point nextNormal{-nextDirection.y * side, nextDirection.x * side};
    const Point summed{previousNormal.x + nextNormal.x, previousNormal.y + nextNormal.y};
    const float summedLength = vectorLength(summed);
    // 半角余弦：cos(θ/2) = sqrt((1 + cosθ) / 2)，斜接长度是半宽的 1/cos(θ/2) 倍。
    const float dot = previousDirection.x * nextDirection.x +
                      previousDirection.y * nextDirection.y;
    // 180° 折返（例如路径沿来路返回，或弧的切线恰好与下一段反向）没有有限的
    // 斜接交点：按法向求交会把 miterFactor 推到几十倍，线头于是甩出视口。圆角
    // 连接在这里应当绕顶点画半圆端帽，其余连接退化为斜切。
    if (dot <= -0.9995f) {
        if (join == LineJoin::Round) {
            const float startAngle = std::atan2(previousNormal.y, previousNormal.x);
            const float sweep = -side * kPi;
            constexpr int kSteps = 16;
            for (int index = 0; index <= kSteps; ++index) {
                const float angle =
                    startAngle + sweep * static_cast<float>(index) / static_cast<float>(kSteps);
                target.push_back(Point{vertex.x + std::cos(angle) * halfWidth,
                                       vertex.y + std::sin(angle) * halfWidth});
            }
            return;
        }
        target.push_back(Point{vertex.x + previousNormal.x * halfWidth,
                               vertex.y + previousNormal.y * halfWidth});
        target.push_back(
            Point{vertex.x + nextNormal.x * halfWidth, vertex.y + nextNormal.y * halfWidth});
        return;
    }
    const float cosineHalf = std::sqrt((std::max)((1.0f + dot) * 0.5f, 1e-8f));
    const float miterFactor = 1.0f / cosineHalf;
    const Point miter =
        summedLength > 1e-6f
            ? Point{vertex.x + summed.x / summedLength * halfWidth * miterFactor,
                    vertex.y + summed.y / summedLength * halfWidth * miterFactor}
            : Point{vertex.x + nextNormal.x * halfWidth, vertex.y + nextNormal.y * halfWidth};

    const float cross = previousDirection.x * nextDirection.y -
                        previousDirection.y * nextDirection.x;
    const bool outer = side > 0.0f ? cross < 0.0f : cross > 0.0f;
    if (!outer) {
        target.push_back(miter);
        return;
    }
    if (join == LineJoin::Miter && miterFactor <= miterLimit) {
        target.push_back(miter);
        return;
    }
    if (join == LineJoin::Round) {
        // 圆角连接：在两条法向之间补弧。外侧法向的夹角就是外角，取较短的那一段。
        const float startAngle = std::atan2(previousNormal.y, previousNormal.x);
        float sweep = std::atan2(nextNormal.y, nextNormal.x) - startAngle;
        while (sweep > kPi) {
            sweep -= 2.0f * kPi;
        }
        while (sweep < -kPi) {
            sweep += 2.0f * kPi;
        }
        const int steps = std::clamp(static_cast<int>(std::ceil(std::abs(sweep) / (kPi / 8.0f))),
                                     2, 32);
        for (int index = 0; index <= steps; ++index) {
            const float angle = startAngle + sweep * static_cast<float>(index) /
                                                 static_cast<float>(steps);
            target.push_back(Point{vertex.x + std::cos(angle) * halfWidth,
                                   vertex.y + std::sin(angle) * halfWidth});
        }
        return;
    }

    // 斜切连接，以及斜接超出限制时的退化：连两条偏移线的端点。
    target.push_back(
        Point{vertex.x + previousNormal.x * halfWidth, vertex.y + previousNormal.y * halfWidth});
    target.push_back(
        Point{vertex.x + nextNormal.x * halfWidth, vertex.y + nextNormal.y * halfWidth});
}

// 端点：把当前这一侧绕到另一侧。`direction` 沿轮廓向外，法向始终取 `side = +1` 那一侧
// ——调用时轮廓正停在该侧，方形端点于是先补当前侧的角再补对侧的角，绕行顺序不会反。
void appendCap(detail::PathBuilder& builder,
               Point vertex,
               Point direction,
               float halfWidth,
               LineCap cap) {
    const Point normal{-direction.y, direction.x};
    switch (cap) {
    case LineCap::Butt:
        break;
    case LineCap::Square:
        builder.lineTo(
            Point{vertex.x + (normal.x + direction.x) * halfWidth,
                  vertex.y + (normal.y + direction.y) * halfWidth});
        builder.lineTo(
            Point{vertex.x + (direction.x - normal.x) * halfWidth,
                  vertex.y + (direction.y - normal.y) * halfWidth});
        break;
    case LineCap::Round: {
        const float startAngle = std::atan2(normal.y, normal.x);
        const int steps = 16;
        for (int index = 1; index <= steps; ++index) {
            const float angle =
                startAngle - kPi * static_cast<float>(index) / static_cast<float>(steps);
            builder.lineTo(Point{vertex.x + std::cos(angle) * halfWidth,
                                 vertex.y + std::sin(angle) * halfWidth});
        }
        break;
    }
    }
}

// 展平后的曲线不会精确回到起点（椭圆圆弧的终点就差几个浮点尾数）。这样一个"几乎
// 重合"的点会让接缝处的两侧方向接近反向，偏移线按斜接求交时甩出几十倍长的尖刺——
// 圆环的轨道描边因此在右边缘画出一根竖直细线。判据按坐标量级放宽，1e-6 的相对误差
// 已经远大于三角函数累积误差。
bool samePoint(Point a, Point b) noexcept {
    const float scale = (std::max)(1.0f, (std::max)((std::max)(std::abs(a.x), std::abs(a.y)),
                                                   (std::max)(std::abs(b.x), std::abs(b.y))));
    return vectorLength(Point{a.x - b.x, a.y - b.y}) <= scale * 1e-6f;
}

// 内侧偏移在曲率半径小于半线宽的圆角上会折成一个极小的自交环（例如半径等于
// 半线宽的圆角内沿只剩一个点，偏移线交点却围绕它抖出一圈亚百分之一 DIP 的
// 碎点）。这些碎点不会被肉眼看见，却会让路径布尔产生大量微小面并在放大时丢掉
// 洞。清理掉相邻的微小步长，把折叠处收敛成一个点。
void removeTinySteps(std::vector<Point>& points, float epsilon) {
    if (points.size() < 2) {
        return;
    }
    std::vector<Point> kept;
    kept.reserve(points.size());
    kept.push_back(points.front());
    for (std::size_t index = 1; index < points.size(); ++index) {
        if (vectorLength(Point{points[index].x - kept.back().x,
                               points[index].y - kept.back().y}) > epsilon) {
            kept.push_back(points[index]);
        }
    }
    points.swap(kept);
}

} // namespace

Path Path::stroked(const StrokeStyle& style) const {
    const float halfWidth = style.effectiveWidth() * 0.5f;
    if (data_ == nullptr || !(halfWidth > 0.0f)) {
        return Path{};
    }

    // 虚线是描边的第一步：先切分中心线，再给每一段加端点（与 SVG 一致）。
    if (!style.dash.isEmpty()) {
        StrokeStyle solid = style;
        solid.dash = DashStyle{};
        return dashed(style.dash).stroked(solid);
    }

    // 偏移把整条带推到轮廓外侧（或内侧）：两条侧线各自按 `offset` 平移，中线因此落在
    // 轮廓外 `offset` 处。开放轮廓的端点会变成不对称的端帽，这里暂不处理（保持原宽）。
    const float leftWidth = halfWidth + style.offset;
    const float rightWidth = halfWidth - style.offset;
    const bool closedOffset = leftWidth > 0.0f && rightWidth > 0.0f;

    detail::PathBuilder combined;
    std::vector<Path> parts;
    for (std::size_t contourIndex = 0; contourIndex < subpathCount(); ++contourIndex) {
        std::span<const Point> points = subpath(contourIndex);
        const bool closed = isSubpathClosed(contourIndex);
        // 闭合轮廓常常把终点又写成起点（`close()`、椭圆都是这样）。接缝本来就靠闭合隐含，
        // 这个多余的点只会制造一个反向的顶点，因此先丢掉。
        if (closed && points.size() > 1 && samePoint(points.back(), points.front())) {
            points = points.first(points.size() - 1);
        }
        const std::size_t count = points.size();
        if (count < 2) {
            continue;
        }
        const bool offsetSides = closed && closedOffset;
        std::vector<Point> left;
        std::vector<Point> right;
        left.reserve(count + 16);
        right.reserve(count + 16);

        // 端点没有连接，只有一条法向；闭合轮廓的每个顶点都是内点，起点两侧都按连接处理。
        const Point firstDirection =
            unitVector(Point{points[1].x - points[0].x, points[1].y - points[0].y});
        const Point lastDirection =
            unitVector(Point{points[count - 1].x - points[count - 2].x,
                             points[count - 1].y - points[count - 2].y});
        if (!closed) {
            left.push_back(Point{points[0].x - firstDirection.y * halfWidth,
                                 points[0].y + firstDirection.x * halfWidth});
            right.push_back(Point{points[0].x + firstDirection.y * halfWidth,
                                  points[0].y - firstDirection.x * halfWidth});
        }
        const std::size_t joinedBegin = closed ? 0 : 1;
        const std::size_t joinedEnd = closed ? count : count - 1;
        for (std::size_t index = joinedBegin; index < joinedEnd; ++index) {
            const Point& previous = points[(index + count - 1) % count];
            const Point& vertex = points[index];
            const Point& next = points[(index + 1) % count];
            const Point previousDirection =
                unitVector(Point{vertex.x - previous.x, vertex.y - previous.y});
            const Point nextDirection = unitVector(Point{next.x - vertex.x, next.y - vertex.y});
            appendSide(left, vertex, previousDirection, nextDirection, 1.0f,
                       offsetSides ? leftWidth : halfWidth, style.join,
                       style.effectiveMiterLimit());
            appendSide(right, vertex, previousDirection, nextDirection, -1.0f,
                       offsetSides ? rightWidth : halfWidth, style.join,
                       style.effectiveMiterLimit());
        }
        if (!closed) {
            left.push_back(Point{points[count - 1].x - lastDirection.y * halfWidth,
                                 points[count - 1].y + lastDirection.x * halfWidth});
            right.push_back(Point{points[count - 1].x + lastDirection.y * halfWidth,
                                  points[count - 1].y - lastDirection.x * halfWidth});
        }

        const float cleanupEpsilon = (std::max)(halfWidth * 0.005f, 1e-4f);
        removeTinySteps(left, cleanupEpsilon);
        removeTinySteps(right, cleanupEpsilon);

        if (left.empty() || right.empty()) {
            continue;
        }

        detail::PathBuilder builder;
        if (closed) {
            // 闭合轮廓没有端点：内外两条环各自闭合。两环走向相反，`NonZero` 填充正好
            // 把内部挖空，只留下描边带。
            builder.moveTo(left.front());
            for (std::size_t index = 1; index < left.size(); ++index) {
                builder.lineTo(left[index]);
            }
            builder.close();
            builder.moveTo(right.back());
            for (std::size_t index = right.size() - 1; index-- > 0;) {
                builder.lineTo(right[index]);
            }
            builder.close();
        } else {
            // 开放轮廓：一侧正向走完，绕过终点，再从另一侧反向回来，最后绕过起点闭合。
            builder.moveTo(left.front());
            for (std::size_t index = 1; index < left.size(); ++index) {
                builder.lineTo(left[index]);
            }
            appendCap(builder, points[count - 1], lastDirection, halfWidth, style.cap);
            for (std::size_t index = right.size(); index-- > 0;) {
                builder.lineTo(right[index]);
            }
            appendCap(builder, points[0], Point{-firstDirection.x, -firstDirection.y}, halfWidth,
                      style.cap);
            builder.close();
        }
        Path piece = builder.build(FillRule::NonZero);
        if (piece.isEmpty()) {
            continue;
        }
        // 同一路径的多个子路径展开成描边带后可能重叠（例如图标的屋顶与屋身）。不合并时
        // 距离场会把重叠轮廓的内部边当成真实边界，放大后在那条线上出现半透明接缝；
        // 只对包围盒相交的块做并集，互不相交的多段/虚线仍走原来的轻量拼接。
        for (std::size_t index = 0; index < parts.size();) {
            if (parts[index].bounds().intersects(piece.bounds())) {
                piece = booleanOp(parts[index], piece, BooleanOp::Union);
                parts.erase(parts.begin() + static_cast<std::ptrdiff_t>(index));
                index = 0;
            } else {
                ++index;
            }
        }
        parts.push_back(std::move(piece));
    }
    if (parts.empty()) {
        return Path{};
    }
    if (parts.size() == 1) {
        return parts.front();
    }
    for (const Path& part : parts) {
        for (std::size_t contourIndex = 0; contourIndex < part.subpathCount(); ++contourIndex) {
            const std::span<const Point> points = part.subpath(contourIndex);
            if (points.size() < 2) {
                continue;
            }
            combined.moveTo(points.front());
            for (std::size_t index = 1; index < points.size(); ++index) {
                combined.lineTo(points[index]);
            }
            if (part.isSubpathClosed(contourIndex)) {
                combined.close();
            }
        }
    }
    return combined.build(FillRule::NonZero);
}

// --- 描边样式 --------------------------------------------------------------

float StrokeStyle::effectiveWidth() const noexcept {
    return std::max(width, 0.0f);
}

float StrokeStyle::outerExtent() const noexcept {
    // 带的外沿 = 中线偏移 + 半个线宽；内缩描边不会伸出轮廓，返回 0。
    return std::max(offset + effectiveWidth() * 0.5f, 0.0f);
}

float StrokeStyle::effectiveMiterLimit() const noexcept {
    return std::max(miterLimit, 1.0f);
}

bool StrokeStyle::isEmpty() const noexcept {
    return !(effectiveWidth() > 0.0f) || brush.isNone();
}

// --- 边框样式 --------------------------------------------------------------

float EdgeStroke::effectiveWidth() const noexcept {
    return std::max(width, 0.0f);
}

bool EdgeStroke::isEmpty() const noexcept {
    return !(effectiveWidth() > 0.0f) || brush.isNone();
}

const EdgeStroke& BorderStyle::edge(BorderEdge which) const noexcept {
    switch (which) {
    case BorderEdge::Top:
        return top;
    case BorderEdge::Right:
        return right;
    case BorderEdge::Bottom:
        return bottom;
    case BorderEdge::Left:
        return left;
    }
    return top;
}

EdgeStroke& BorderStyle::edge(BorderEdge which) noexcept {
    return const_cast<EdgeStroke&>(std::as_const(*this).edge(which));
}

bool BorderStyle::isEmpty() const noexcept {
    if (!(opacity > 0.0f)) {
        return true;
    }
    return top.isEmpty() && right.isEmpty() && bottom.isEmpty() && left.isEmpty();
}

Rect BorderStyle::innerBounds(const Rect& bounds) const noexcept {
    const float leftWidth = left.effectiveWidth();
    const float topWidth = top.effectiveWidth();
    const float rightWidth = right.effectiveWidth();
    const float bottomWidth = bottom.effectiveWidth();
    const float width = bounds.width - leftWidth - rightWidth;
    const float height = bounds.height - topWidth - bottomWidth;
    if (!(width > 0.0f) || !(height > 0.0f)) {
        return Rect{};
    }
    return Rect{bounds.x + leftWidth, bounds.y + topWidth, width, height};
}

CornerRadii BorderStyle::innerRadii(const CornerRadii& outer) const noexcept {
    const float leftWidth = left.effectiveWidth();
    const float topWidth = top.effectiveWidth();
    const float rightWidth = right.effectiveWidth();
    const float bottomWidth = bottom.effectiveWidth();
    // 每个角按相邻两条边宽收缩，且不低于 0，从而让描边带在转角处保持恒定厚度。
    return CornerRadii{std::max(outer.topLeft - std::max(leftWidth, topWidth), 0.0f),
                       std::max(outer.topRight - std::max(rightWidth, topWidth), 0.0f),
                       std::max(outer.bottomRight - std::max(rightWidth, bottomWidth), 0.0f),
                       std::max(outer.bottomLeft - std::max(leftWidth, bottomWidth), 0.0f)};
}

// --- 轮廓长度 --------------------------------------------------------------

namespace detail {

float polygonPerimeter(std::span<const Point> points) noexcept {
    if (points.size() < 2) {
        return 0.0f;
    }
    float total = 0.0f;
    for (std::size_t index = 0; index < points.size(); ++index) {
        const Point& from = points[index];
        const Point& to = points[(index + 1) % points.size()];
        const float dx = to.x - from.x;
        const float dy = to.y - from.y;
        total += std::sqrt(dx * dx + dy * dy);
    }
    return total;
}

float ellipsePerimeter(Size radius) noexcept {
    const float a = std::max(radius.width, 0.0f);
    const float b = std::max(radius.height, 0.0f);
    if (!(a > 0.0f) || !(b > 0.0f)) {
        return 0.0f;
    }
    // Ramanujan 第二近似。
    const float h = (a - b) * (a - b) / ((a + b) * (a + b));
    return std::numbers::pi_v<float> * (a + b) *
           (1.0f + 3.0f * h / (10.0f + std::sqrt(4.0f - 3.0f * h)));
}

float roundedBoxPerimeter(Size size, float radius) noexcept {
    const float width = std::max(size.width, 0.0f);
    const float height = std::max(size.height, 0.0f);
    if (!(width > 0.0f) || !(height > 0.0f)) {
        return 0.0f;
    }
    // 会重叠的半径按与 SDF 相同的方式缩放，使周长与实际绘制的形状一致。
    const float clamped = std::clamp(radius, 0.0f, std::min(width, height) * 0.5f);
    const float straight = 2.0f * ((width - 2.0f * clamped) + (height - 2.0f * clamped));
    const float arcs = 2.0f * std::numbers::pi_v<float> * clamped;
    return straight + arcs;
}

} // namespace detail

} // namespace jewel
