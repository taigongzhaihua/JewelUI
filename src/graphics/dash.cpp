#include <jewel/graphics/dash_style.hpp>

#include <jewel/graphics/path.hpp>
#include <jewel/graphics/detail/path_builder.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

#include "graphics/dash_internal.hpp"
#include "graphics/path_internal.hpp"

namespace jewel {

namespace {

float sumOf(const std::vector<float>& entries) noexcept {
    float total = 0.0f;
    for (const float entry : entries) {
        total += entry;
    }
    return total;
}

} // namespace

bool DashStyle::isEmpty() const noexcept {
    return !(period() > 0.0f);
}

std::vector<float> DashStyle::normalizedPattern() const {
    if (pattern.empty()) {
        return {};
    }
    std::vector<float> entries;
    entries.reserve(pattern.size() * 2);
    for (const float value : pattern) {
        // 负的段长会让虚线反向推进；按 CSS 规则裁剪掉。
        entries.push_back(std::max(value, 0.0f));
    }
    if (entries.size() % 2 != 0) {
        // 奇数个段长会重复一次，使实线与空白始终交替，与 SVG 一致。
        const std::vector<float> head(entries.begin(), entries.end());
        entries.insert(entries.end(), head.begin(), head.end());
    }
    return entries;
}

float DashStyle::period() const noexcept {
    return sumOf(normalizedPattern());
}

DashStyle DashStyle::adjustedForPerimeter(float perimeter) const {
    if (!adjustToPerimeter || !(perimeter > 0.0f)) {
        return *this;
    }
    const float current = period();
    if (!(current > 0.0f)) {
        return *this;
    }
    // 让整数个周期正好铺满轮廓；至少保留一个，使长于轮廓的虚线被压缩而不是裁掉。
    const float periods = std::max(std::round(perimeter / current), 1.0f);
    const float scale = perimeter / (periods * current);

    DashStyle adjusted = *this;
    for (float& entry : adjusted.pattern) {
        entry = std::max(entry, 0.0f) * scale;
    }
    // 保持相同相位比例，使偏移动画在重新缩放虚线段时仍然连续。
    adjusted.offset = offset * scale;
    return adjusted;
}

bool DashStyle::isOn(float arcLength) const {
    const std::vector<float> entries = normalizedPattern();
    const float total = sumOf(entries);
    if (!(total > 0.0f)) {
        // 没有虚线设置：整条轮廓都绘制。
        return true;
    }
    float phase = std::fmod(arcLength - offset, total);
    if (phase < 0.0f) {
        phase += total;
    }
    bool on = true;
    for (const float entry : entries) {
        if (phase < entry) {
            return on;
        }
        phase -= entry;
        on = !on;
    }
    return on;
}

namespace detail {

void dashPieces(const DashStyle& dash, float length, bool closed, std::vector<DashPiece>& out) {
    out.clear();
    if (!(length > 0.0f)) {
        return;
    }
    const std::vector<float> entries = dash.normalizedPattern();
    const float total = sumOf(entries);
    if (!(total > 0.0f)) {
        out.push_back(DashPiece{0.0f, length, false});
        return;
    }

    // 相位与 `DashStyle::isOn` 完全一致：模式位置 = (弧长 - offset) 对周期取模。
    float phase = std::fmod(-dash.offset, total);
    if (phase < 0.0f) {
        phase += total;
    }
    std::size_t index = 0;
    while (index + 1 < entries.size() && phase >= entries[index]) {
        phase -= entries[index];
        ++index;
    }
    bool on = index % 2 == 0;
    float remaining = entries[index] - phase;

    float position = 0.0f;
    while (position < length) {
        // 零长度段跳过，否则推进不会前进。
        if (!(remaining > 0.0f)) {
            index = (index + 1) % entries.size();
            on = !on;
            remaining = entries[index];
            continue;
        }
        const float step = std::min(remaining, length - position);
        if (on) {
            if (!out.empty() && out.back().end == position && !out.back().wraps) {
                out.back().end = position + step;
            } else {
                out.push_back(DashPiece{position, position + step, false});
            }
        }
        position += step;
        remaining -= step;
        if (remaining <= 0.0f) {
            index = (index + 1) % entries.size();
            on = !on;
            remaining = entries[index];
        }
    }

    // 闭合轮廓：起点与终点属于同一段实线时，把它合成一条环绕接缝的连续子路径。
    if (closed && out.size() >= 2 && out.front().begin == 0.0f && out.back().end == length) {
        DashPiece merged{out.back().begin, out.front().end, true};
        out.erase(out.begin());
        out.pop_back();
        out.push_back(merged);
    }
}

} // namespace detail

namespace {

// 沿折线取距离 `distance` 处的点，以及它所在线段的序号。
Point pointAt(const std::span<const Point> points, float distance, bool closed) {
    const std::size_t count = points.size();
    const std::size_t edges = closed ? count : count - 1;
    float walked = 0.0f;
    for (std::size_t index = 0; index < edges; ++index) {
        const Point& a = points[index];
        const Point& b = points[(index + 1) % count];
        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        const float length = std::sqrt(dx * dx + dy * dy);
        if (walked + length >= distance || index + 1 == edges) {
            const float t = length > 0.0f ? std::clamp((distance - walked) / length, 0.0f, 1.0f)
                                          : 0.0f;
            return Point{a.x + dx * t, a.y + dy * t};
        }
        walked += length;
    }
    return points.back();
}

// 折线总长；闭合轮廓含收尾一段。
float polylineLength(const std::span<const Point> points, bool closed) {
    const std::size_t count = points.size();
    const std::size_t edges = closed ? count : count - 1;
    float total = 0.0f;
    for (std::size_t index = 0; index < edges; ++index) {
        const Point& a = points[index];
        const Point& b = points[(index + 1) % count];
        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        total += std::sqrt(dx * dx + dy * dy);
    }
    return total;
}

// 把一段中心线追加为一条开放子路径。`wraps` 时区间跨过闭合轮廓的起点，因此沿轮廓
// 多走一圈，把接缝两侧的顶点连成同一条子路径——端点只加在真正的两端。
void appendPiece(detail::PathBuilder& builder,
                 const std::span<const Point> points,
                 bool closed,
                 float length,
                 const detail::DashPiece& piece) {
    const float begin = std::clamp(piece.begin, 0.0f, length);
    float end = piece.end;
    if (piece.wraps && end < begin) {
        end += length;
    }
    if (end < begin) {
        end = begin;
    }

    builder.moveTo(pointAt(points, begin, closed));
    const std::size_t count = points.size();
    const std::size_t edges = closed ? count : count - 1;
    const std::size_t limit = piece.wraps ? edges * 2 : edges;
    float walked = 0.0f;
    for (std::size_t step = 0; step < limit; ++step) {
        const std::size_t index = step % edges;
        const Point& a = points[index];
        const Point& b = points[(index + 1) % count];
        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        const float next = walked + std::sqrt(dx * dx + dy * dy);
        if (next > begin && next < end) {
            builder.lineTo(b);
        }
        walked = next;
        if (walked >= end) {
            break;
        }
    }
    // 收尾点：不跨接缝时直接落在线段上，跨接缝时退回轮廓起点一侧的等价值。
    const float tail = end > length ? end - length : end;
    builder.lineTo(pointAt(points, tail, closed));
}

} // namespace

Path Path::dashed(const DashStyle& dash) const {
    if (data_ == nullptr || dash.isEmpty()) {
        return *this;
    }
    std::vector<detail::DashPiece> pieces;
    detail::PathBuilder builder;
    bool any = false;
    for (const detail::PathContour& contour : data_->contours) {
        const std::span<const Point> points{contour.points};
        if (points.size() < 2) {
            continue;
        }
        const float length = polylineLength(points, contour.closed);
        detail::dashPieces(dash, length, contour.closed, pieces);
        for (const detail::DashPiece& piece : pieces) {
            appendPiece(builder, points, contour.closed, length, piece);
            any = true;
        }
    }
    if (!any) {
        return Path{};
    }
    return builder.build(FillRule::NonZero);
}

} // namespace jewel
