#include <jewel/graphics/detail/path_builder.hpp>
#include <jewel/graphics/path.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "graphics/path_cache.hpp"
#include "graphics/path_internal.hpp"

namespace jewel {

namespace {

// 定点网格 1/4096 DIP。输入顶点与交点都吸附到网格，串接轮廓时端点因此可以逐位比较，
// 不需要带容差的点匹配。
constexpr double kGridScale = 4096.0;
constexpr double kTwoPi = 6.283185307179586476925;

struct GridPoint {
    std::int32_t x = 0;
    std::int32_t y = 0;

    friend bool operator==(const GridPoint&, const GridPoint&) = default;
};

struct GridPointHash {
    std::size_t operator()(const GridPoint& point) const noexcept {
        const std::uint64_t packed =
            (static_cast<std::uint64_t>(static_cast<std::uint32_t>(point.x)) << 32) |
            static_cast<std::uint64_t>(static_cast<std::uint32_t>(point.y));
        return std::hash<std::uint64_t>{}(packed);
    }
};

// 结果边界上的一条有向边，内部始终位于它的左侧。
struct DirectedEdge {
    GridPoint from;
    GridPoint to;

    friend bool operator==(const DirectedEdge&, const DirectedEdge&) = default;
};

struct DirectedEdgeHash {
    std::size_t operator()(const DirectedEdge& edge) const noexcept {
        const GridPointHash hash;
        std::size_t seed = hash(edge.from);
        seed ^= hash(edge.to) + 0x9E3779B97F4A7C15ull + (seed << 6) + (seed >> 2);
        return seed;
    }
};

// 把网格坐标吸附成整数格点，并夹在可表示范围内。
std::int32_t snapToGrid(double gridValue) noexcept {
    if (!(gridValue > -2.0e9)) {
        return -2000000000;
    }
    if (!(gridValue < 2.0e9)) {
        return 2000000000;
    }
    return static_cast<std::int32_t>(std::llround(gridValue));
}

std::int32_t toGrid(float value) noexcept {
    return snapToGrid(static_cast<double>(value) * kGridScale);
}

Point toDip(GridPoint point) noexcept {
    return Point{static_cast<float>(static_cast<double>(point.x) / kGridScale),
                 static_cast<float>(static_cast<double>(point.y) / kGridScale)};
}

// 一个输入多边形：按填充语义显式闭合，首尾不重复。
using Polygon = std::vector<GridPoint>;

// 一条待切分的输入边。
struct WorkEdge {
    GridPoint from;
    GridPoint to;
    // 落在边内部的切点，按参数升序去重后使用。
    std::vector<std::pair<double, GridPoint>> cuts;
    // 整数包围盒：内层两两求交前先用它剔除，绝大多数边对因此不进除法。
    std::int32_t minX = 0;
    std::int32_t minY = 0;
    std::int32_t maxX = 0;
    std::int32_t maxY = 0;
};

// 两条边的包围盒是否相交；整数比较，无浮点误差。
bool boxesOverlap(const WorkEdge& a, const WorkEdge& b) noexcept {
    return a.minX <= b.maxX && b.minX <= a.maxX && a.minY <= b.maxY && b.minY <= a.maxY;
}

// 射线与多边形的交叉统计。
struct CrossingCount {
    int winding = 0;   ///< 环绕数，带符号。
    int crossings = 0; ///< 交叉次数，不带符号。
};

void appendPolygon(const Path& path, std::vector<Polygon>& polygons) {
    for (std::size_t index = 0; index < path.subpathCount(); ++index) {
        const std::span<const Point> points = path.subpath(index);
        Polygon polygon;
        polygon.reserve(points.size());
        for (const Point& point : points) {
            const GridPoint snapped{toGrid(point.x), toGrid(point.y)};
            if (!polygon.empty() && polygon.back() == snapped) {
                continue;
            }
            polygon.push_back(snapped);
        }
        // 填充语义下开放子路径也闭合，因此首尾重合的顶点要收掉。
        while (polygon.size() >= 2 && polygon.front() == polygon.back()) {
            polygon.pop_back();
        }
        if (polygon.size() < 3) {
            // 零面积的退化轮廓对绕数没有贡献。
            continue;
        }
        polygons.push_back(std::move(polygon));
    }
}

CrossingCount countCrossings(const std::vector<Polygon>& polygons, Point point) noexcept {
    CrossingCount count;
    for (const Polygon& polygon : polygons) {
        const std::size_t size = polygon.size();
        for (std::size_t index = 0; index < size; ++index) {
            const Point a = toDip(polygon[index]);
            const Point b = toDip(polygon[(index + 1) % size]);
            if (a.y == b.y) {
                continue;
            }
            // 半开区间：恰好穿过顶点的射线只算一次。
            const bool upward = b.y > a.y;
            if ((upward && !(point.y >= a.y && point.y < b.y)) ||
                (!upward && !(point.y >= b.y && point.y < a.y))) {
                continue;
            }
            const double t = (static_cast<double>(point.y) - a.y) / (b.y - a.y);
            const double x = a.x + t * (static_cast<double>(b.x) - a.x);
            if (!(x > point.x)) {
                continue;
            }
            ++count.crossings;
            count.winding += upward ? 1 : -1;
        }
    }
    return count;
}

bool inside(const CrossingCount& count, FillRule rule) noexcept {
    return rule == FillRule::EvenOdd ? (count.crossings % 2) != 0 : count.winding != 0;
}

bool combine(bool inA, bool inB, BooleanOp op) noexcept {
    switch (op) {
    case BooleanOp::Union:
        return inA || inB;
    case BooleanOp::Intersect:
        return inA && inB;
    case BooleanOp::Subtract:
        return inA && !inB;
    case BooleanOp::Exclude:
        return inA != inB;
    }
    return false;
}

std::vector<WorkEdge> collectEdges(const std::vector<Polygon>& polygons) {
    std::vector<WorkEdge> edges;
    for (const Polygon& polygon : polygons) {
        const std::size_t size = polygon.size();
        for (std::size_t index = 0; index < size; ++index) {
            const GridPoint from = polygon[index];
            const GridPoint to = polygon[(index + 1) % size];
            if (from == to) {
                continue;
            }
            edges.push_back(WorkEdge{from,
                                     to,
                                     {},
                                     (std::min)(from.x, to.x),
                                     (std::min)(from.y, to.y),
                                     (std::max)(from.x, to.x),
                                     (std::max)(from.y, to.y)});
        }
    }
    return edges;
}

// 把计算出的交点吸附到网格后记入 `target` 的切点表。
//
// 坐标已经是网格单位，只需取整；参数在区间内部时才记录，端点处的交点由相邻边
// 自己带到。
void addCut(WorkEdge& target, double parameter, double gridX, double gridY) {
    if (!(parameter > 0.0) || !(parameter < 1.0)) {
        return;
    }
    for (const auto& [existing, point] : target.cuts) {
        if (existing == parameter) {
            return;
        }
    }
    target.cuts.emplace_back(parameter, GridPoint{snapToGrid(gridX), snapToGrid(gridY)});
}

// 求两条边的交点参数，分别写入两者的切点表。
//
// 严格相交时两边都切；T 形接触只切被穿过的那条；共线重叠时把对方的端点投影到
// 自己身上，重叠区间的端点因此成为两边的切点。
void splitAtIntersections(WorkEdge& first, WorkEdge& second) {
    const double px = first.from.x;
    const double py = first.from.y;
    const double rx = static_cast<double>(first.to.x) - px;
    const double ry = static_cast<double>(first.to.y) - py;
    const double qx = second.from.x;
    const double qy = second.from.y;
    const double sx = static_cast<double>(second.to.x) - qx;
    const double sy = static_cast<double>(second.to.y) - qy;
    const double denominator = rx * sy - ry * sx;
    const double dx = qx - px;
    const double dy = qy - py;

    if (denominator != 0.0) {
        const double t = (dx * sy - dy * sx) / denominator;
        const double u = (dx * ry - dy * rx) / denominator;
        const bool insideFirst = t > 0.0 && t < 1.0;
        const bool insideSecond = u > 0.0 && u < 1.0;
        if (!insideFirst && !insideSecond) {
            return;
        }
        const double hitX = px + t * rx;
        const double hitY = py + t * ry;
        if (insideFirst) {
            addCut(first, t, hitX, hitY);
        }
        if (insideSecond) {
            addCut(second, u, hitX, hitY);
        }
        return;
    }

    // 平行：只有共线时才需要处理重叠区间。
    if (dx * ry - dy * rx != 0.0) {
        return;
    }
    const auto project = [](GridPoint point, GridPoint from, double ex, double ey,
                            double lengthSquared) {
        const double vx = static_cast<double>(point.x) - from.x;
        const double vy = static_cast<double>(point.y) - from.y;
        return (vx * ex + vy * ey) / lengthSquared;
    };
    const double firstLengthSquared = rx * rx + ry * ry;
    const double secondLengthSquared = sx * sx + sy * sy;
    if (!(firstLengthSquared > 0.0) || !(secondLengthSquared > 0.0)) {
        return;
    }
    for (const GridPoint point : {second.from, second.to}) {
        const double t = project(point, first.from, rx, ry, firstLengthSquared);
        addCut(first, t, static_cast<double>(point.x), static_cast<double>(point.y));
    }
    for (const GridPoint point : {first.from, first.to}) {
        const double u = project(point, second.from, sx, sy, secondLengthSquared);
        addCut(second, u, static_cast<double>(point.x), static_cast<double>(point.y));
    }
}

std::vector<DirectedEdge> splitEdge(const WorkEdge& edge) {
    std::vector<std::pair<double, GridPoint>> cuts = edge.cuts;
    std::sort(cuts.begin(), cuts.end(),
              [](const auto& lhs, const auto& rhs) { return lhs.first < rhs.first; });
    std::vector<DirectedEdge> pieces;
    GridPoint previous = edge.from;
    for (const auto& [parameter, point] : cuts) {
        if (point == previous || point == edge.to) {
            continue;
        }
        pieces.push_back(DirectedEdge{previous, point});
        previous = point;
    }
    if (!(previous == edge.to)) {
        pieces.push_back(DirectedEdge{previous, edge.to});
    }
    return pieces;
}

// 在边的中点左侧取一个采样点：这点落在该有向边左侧的那个面里。
//
// 采样距离取边长四分之一与 0.01 DIP 的较小值——比网格（1/4096 DIP）大得多，
// 比扁平化容差（0.02 DIP）小得多，因此不会被网格吸附吞掉，也不会越过相邻轮廓。
// edge：待采样的有向边。
// 返回：面上的一点；边退化到网格以下时为空。
std::optional<Point> leftSample(const DirectedEdge& edge) {
    const Point from = toDip(edge.from);
    const Point to = toDip(edge.to);
    const double dx = static_cast<double>(to.x) - from.x;
    const double dy = static_cast<double>(to.y) - from.y;
    const double length = std::sqrt(dx * dx + dy * dy);
    if (!(length > 1.0 / kGridScale)) {
        return std::nullopt;
    }
    const double epsilon = std::min(0.01, length * 0.25);
    const double midX = (static_cast<double>(from.x) + to.x) * 0.5;
    const double midY = (static_cast<double>(from.y) + to.y) * 0.5;
    return Point{static_cast<float>(midX - dy / length * epsilon),
                 static_cast<float>(midY + dx / length * epsilon)};
}

// 轮廓的有符号面积，单位是网格格数的平方。
double contourArea(const std::vector<GridPoint>& contour) noexcept {
    double total = 0.0;
    for (std::size_t index = 0; index < contour.size(); ++index) {
        const GridPoint& a = contour[index];
        const GridPoint& b = contour[(index + 1) % contour.size()];
        total += static_cast<double>(a.x) * b.y - static_cast<double>(b.x) * a.y;
    }
    return total * 0.5;
}

// 把全部切分后的边收成排列的半边。
//
// 每条不重复的几何边贡献两条方向相反的半边，于是“面的边界”在结构上必然闭合；
// 两个操作数共线的重叠边在这里按无向边去重，只剩下一条。
// edges：已按交点切分的边。
// 返回：半边列表，长度为几何边数的两倍。
std::vector<DirectedEdge> collectHalfEdges(const std::vector<WorkEdge>& edges) {
    std::unordered_set<DirectedEdge, DirectedEdgeHash> seen;
    std::vector<DirectedEdge> halfEdges;
    for (const WorkEdge& edge : edges) {
        for (const DirectedEdge& piece : splitEdge(edge)) {
            const DirectedEdge key = piece.from.x < piece.to.x ||
                                             (piece.from.x == piece.to.x && piece.from.y < piece.to.y)
                                         ? piece
                                         : DirectedEdge{piece.to, piece.from};
            if (!seen.insert(key).second) {
                continue;
            }
            halfEdges.push_back(piece);
            halfEdges.push_back(DirectedEdge{piece.to, piece.from});
        }
    }
    return halfEdges;
}

// 把半边分解成面的环。
//
// 每个顶点的后继取“从反向半边开始顺时针扫过的第一条出边”，这条规则把内部始终留在
// 左侧，因此每个环就是一片面的边界；环由结构保证闭合，不会出现断链。
// halfEdges：半边列表，反向半边与正向半边相邻（下标异或 1）。
// 返回：面的边界环，每项是半边下标按绕行顺序排列。
std::vector<std::vector<std::size_t>> buildFaceCycles(const std::vector<DirectedEdge>& halfEdges) {
    std::unordered_map<GridPoint, std::vector<std::size_t>, GridPointHash> outgoing;
    for (std::size_t index = 0; index < halfEdges.size(); ++index) {
        outgoing[halfEdges[index].from].push_back(index);
    }

    std::vector<std::size_t> next(halfEdges.size(), halfEdges.size());
    for (std::size_t index = 0; index < halfEdges.size(); ++index) {
        const DirectedEdge& edge = halfEdges[index];
        const auto candidates = outgoing.find(edge.to);
        if (candidates == outgoing.end()) {
            continue;
        }
        const double back = std::atan2(static_cast<double>(edge.from.y) - edge.to.y,
                                       static_cast<double>(edge.from.x) - edge.to.x);
        double bestTurn = 0.0;
        for (const std::size_t candidate : candidates->second) {
            // 反向半边本身不能当选，否则每个环都会退化成来回两下。
            if (candidate == (index ^ 1u)) {
                continue;
            }
            const DirectedEdge& out = halfEdges[candidate];
            const double outX = static_cast<double>(out.to.x) - out.from.x;
            const double outY = static_cast<double>(out.to.y) - out.from.y;
            if (outX == 0.0 && outY == 0.0) {
                continue;
            }
            double turn = std::fmod(back - std::atan2(outY, outX), kTwoPi);
            if (turn < 0.0) {
                turn += kTwoPi;
            }
            if (next[index] == halfEdges.size() || turn < bestTurn) {
                bestTurn = turn;
                next[index] = candidate;
            }
        }
    }

    std::vector<bool> used(halfEdges.size(), false);
    std::vector<std::vector<std::size_t>> cycles;
    for (std::size_t seed = 0; seed < halfEdges.size(); ++seed) {
        if (used[seed] || next[seed] == halfEdges.size()) {
            continue;
        }
        std::vector<std::size_t> cycle;
        std::size_t current = seed;
        while (!used[current]) {
            used[current] = true;
            cycle.push_back(current);
            current = next[current];
            if (current == halfEdges.size()) {
                break;
            }
        }
        if (!cycle.empty()) {
            cycles.push_back(std::move(cycle));
        }
    }
    return cycles;
}

// 把保留下来的半边串成闭合轮廓。
//
// 保留下来的半边都是“结果内部的面与外部相邻”的边界，因此在每个顶点上必然成对出现；
// 后继仍取“从反向半边开始顺时针扫过的第一条出边”，这样即使两片结果面在一点相接，
// 也会沿着各自的边界绕完再合并。
// halfEdges：半边列表。
// keep：该半边是否属于结果边界。
// 返回：闭合轮廓，每项的顶点由各半边的起点按顺序组成。
std::vector<std::vector<DirectedEdge>> chainBoundary(const std::vector<DirectedEdge>& halfEdges,
                                                     const std::vector<bool>& keep) {
    std::unordered_map<GridPoint, std::vector<std::size_t>, GridPointHash> outgoing;
    for (std::size_t index = 0; index < halfEdges.size(); ++index) {
        if (keep[index]) {
            outgoing[halfEdges[index].from].push_back(index);
        }
    }

    std::vector<bool> used(halfEdges.size(), false);
    std::vector<std::vector<DirectedEdge>> contours;
    for (std::size_t seed = 0; seed < halfEdges.size(); ++seed) {
        if (!keep[seed] || used[seed]) {
            continue;
        }
        std::vector<DirectedEdge> contour;
        const GridPoint start = halfEdges[seed].from;
        std::size_t current = seed;
        bool closed = false;
        while (true) {
            used[current] = true;
            contour.push_back(halfEdges[current]);
            const GridPoint tip = halfEdges[current].to;
            if (tip == start && contour.size() >= 3) {
                closed = true;
                break;
            }
            const auto candidates = outgoing.find(tip);
            if (candidates == outgoing.end()) {
                break;
            }
            const double back = std::atan2(
                static_cast<double>(halfEdges[current].from.y) - tip.y,
                static_cast<double>(halfEdges[current].from.x) - tip.x);
            double bestTurn = 0.0;
            std::size_t best = halfEdges.size();
            for (const std::size_t candidate : candidates->second) {
                if (used[candidate] || candidate == (current ^ 1u)) {
                    continue;
                }
                const double outX =
                    static_cast<double>(halfEdges[candidate].to.x) - halfEdges[candidate].from.x;
                const double outY =
                    static_cast<double>(halfEdges[candidate].to.y) - halfEdges[candidate].from.y;
                if (outX == 0.0 && outY == 0.0) {
                    continue;
                }
                double turn = std::fmod(back - std::atan2(outY, outX), kTwoPi);
                if (turn < 0.0) {
                    turn += kTwoPi;
                }
                if (best == halfEdges.size() || turn < bestTurn) {
                    bestTurn = turn;
                    best = candidate;
                }
            }
            if (best == halfEdges.size()) {
                break;
            }
            current = best;
        }
        if (!closed) {
            continue;
        }
        std::vector<GridPoint> points;
        points.reserve(contour.size());
        for (const DirectedEdge& edge : contour) {
            points.push_back(edge.from);
        }
        if (contourArea(points) == 0.0) {
            continue;
        }
        contours.push_back(std::move(contour));
    }
    return contours;
}

Path buildResult(const std::vector<std::vector<DirectedEdge>>& cycles) {
    if (cycles.empty()) {
        return Path{};
    }
    detail::PathBuilder builder;
    for (const std::vector<DirectedEdge>& cycle : cycles) {
        builder.moveTo(toDip(cycle.front().from));
        for (const DirectedEdge& edge : cycle) {
            builder.lineTo(toDip(edge.to));
        }
        builder.close();
    }
    return builder.build(FillRule::NonZero);
}

} // namespace

Path booleanOp(const Path& a, const Path& b, BooleanOp op) {
    if (a.isEmpty() || b.isEmpty()) {
        // 空集是这组运算的单位元：并集与异或留下另一个操作数，交集必为空，
        // 差集只在左操作数非空时保留左操作数。
        if (op == BooleanOp::Intersect) {
            return Path{};
        }
        if (a.isEmpty()) {
            return op == BooleanOp::Union || op == BooleanOp::Exclude ? b : Path{};
        }
        return a;
    }
    if (const std::optional<Path> cached = detail::lookupBoolean(a, b, op); cached.has_value()) {
        return *cached;
    }

    std::vector<Polygon> polygonsA;
    std::vector<Polygon> polygonsB;
    appendPolygon(a, polygonsA);
    appendPolygon(b, polygonsB);

    std::vector<WorkEdge> edges = collectEdges(polygonsA);
    {
        std::vector<WorkEdge> other = collectEdges(polygonsB);
        edges.insert(edges.end(), other.begin(), other.end());
    }

    // 全部边两两求交：A×A、A×B 与 B×B 都要切分，自交输入才能得到正确的区域边界。
    // 先比包围盒：不相交的边对不进入除法，星形、图标一类稀疏轮廓因此省掉大部分工作。
    for (std::size_t first = 0; first < edges.size(); ++first) {
        for (std::size_t second = first + 1; second < edges.size(); ++second) {
            if (!boxesOverlap(edges[first], edges[second])) {
                continue;
            }
            splitAtIntersections(edges[first], edges[second]);
        }
    }

    const FillRule ruleA = a.fillRule();
    const FillRule ruleB = b.fillRule();
    const std::vector<DirectedEdge> halfEdges = collectHalfEdges(edges);

    // 排列把平面分成若干片。一片面里任意一点的内外相同，所以每片只判定一次；
    // 结果区域 = 判定为内部的那些面，结果边界 = 恰好一侧属于结果的边。
    std::vector<bool> insideFace(halfEdges.size(), false);
    for (const std::vector<std::size_t>& face : buildFaceCycles(halfEdges)) {
        if (face.empty()) {
            continue;
        }
        // 采样边取环上最长的一条：近乎退化的尖角处挤着最短的几条，从那里侧移一个
        // 亚像素距离就可能落到面外。
        std::size_t widest = face.front();
        double widestLength = -1.0;
        for (const std::size_t index : face) {
            const DirectedEdge& edge = halfEdges[index];
            const double dx = static_cast<double>(edge.to.x) - edge.from.x;
            const double dy = static_cast<double>(edge.to.y) - edge.from.y;
            const double length = dx * dx + dy * dy;
            if (length > widestLength) {
                widestLength = length;
                widest = index;
            }
        }
        const std::optional<Point> sample = leftSample(halfEdges[widest]);
        if (!sample.has_value()) {
            continue;
        }
        const bool inResult =
            combine(inside(countCrossings(polygonsA, *sample), ruleA),
                    inside(countCrossings(polygonsB, *sample), ruleB), op);
        for (const std::size_t index : face) {
            insideFace[index] = inResult;
        }
    }
    std::vector<bool> keep(halfEdges.size(), false);
    for (std::size_t index = 0; index < halfEdges.size(); ++index) {
        keep[index] = insideFace[index] && !insideFace[index ^ 1u];
    }

    const Path result = buildResult(chainBoundary(halfEdges, keep));
    detail::storeBoolean(a, b, op, result);
    return result;
}
} // namespace jewel
