#include <jewel/graphics/border_style.hpp>
#include <jewel/graphics/dash_style.hpp>
#include <jewel/graphics/stroke_style.hpp>

#include "graphics/stroke_metrics.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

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

// --- 虚线样式 --------------------------------------------------------------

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

// --- 描边样式 --------------------------------------------------------------

float StrokeStyle::effectiveWidth() const noexcept {
    return std::max(width, 0.0f);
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
