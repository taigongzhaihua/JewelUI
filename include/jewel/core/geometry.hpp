#pragma once

/// @file
/// @brief 设备无关像素（DIP）下的基础几何值类型。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <algorithm>

/// @brief JewelUI 根命名空间。
namespace jewel {

/// @brief 设备无关像素（DIP，96 DPI 基准）下的基础几何类型。
///
/// 这些类型位于基础模块，因为每一层都要使用：平台后端用 DIP 报告客户区，
/// UI 用 DIP 布局，渲染器消费 DIP 场景。`jewel/graphics/geometry.hpp` 转发
/// 到此处，因此面向图形的 include 仍然可用。

/// @brief 设备无关像素下的位置。
struct Point {
    float x = 0.0f; ///< 水平坐标，单位 DIP。
    float y = 0.0f; ///< 垂直坐标，单位 DIP。

    /// @brief 按坐标比较两个点。
    /// @param[in] other 待比较的点。
    /// @return 坐标完全相等时为 `true`。
    friend bool operator==(const Point&, const Point&) = default;
};

/// @brief 设备无关像素下的尺寸。
struct Size {
    float width = 0.0f;  ///< 宽度，单位 DIP。
    float height = 0.0f; ///< 高度，单位 DIP。

    /// @brief 按宽高比较两个尺寸。
    /// @param[in] other 待比较的尺寸。
    /// @return 宽高完全相等时为 `true`。
    friend bool operator==(const Size&, const Size&) = default;
};

/// @brief DIP 下的轴对齐矩形。
///
/// 负宽高不会被规范化，约定由调用方维护（布局产出的尺寸非负）。
struct Rect {
    float x = 0.0f;      ///< 左边缘，单位 DIP。
    float y = 0.0f;      ///< 上边缘，单位 DIP。
    float width = 0.0f;  ///< 宽度，单位 DIP。
    float height = 0.0f; ///< 高度，单位 DIP。

    /// @brief 右边缘坐标。
    /// @return `x + width`。
    float right() const noexcept { return x + width; }

    /// @brief 下边缘坐标。
    /// @return `y + height`。
    float bottom() const noexcept { return y + height; }

    /// @brief 判断矩形是否没有面积。
    /// @return 宽或高不为正时为 `true`；NaN 尺寸也算空。
    bool isEmpty() const noexcept { return !(width > 0.0f) || !(height > 0.0f); }

    /// @brief 判断点是否在矩形内。
    ///
    /// 采用半开区间，与渲染器裁剪和命中测试一致：左/上边缘属于内部，
    /// 右/下边缘不属于。
    /// @param[in] point 查询点。
    /// @return 点在内部时为 `true`。
    bool contains(Point point) const noexcept {
        return point.x >= x && point.x < right() && point.y >= y && point.y < bottom();
    }

    /// @brief 判断两个矩形是否共享内部面积。
    /// @param[in] other 待比较的矩形。
    /// @return 有重叠时为 `true`；仅边缘接触不算重叠。
    bool intersects(const Rect& other) const noexcept {
        return x < other.right() && other.x < right() && y < other.bottom() && other.y < bottom();
    }

    /// @brief 求两个矩形的交集。
    ///
    /// 不相交时在裁剪后的角点返回空矩形，因此结果始终可用。
    /// @param[in] other 待求交的矩形。
    /// @return 交集矩形。
    Rect intersected(const Rect& other) const noexcept {
        const float left = (std::max)(x, other.x);
        const float top = (std::max)(y, other.y);
        const float rightEdge = (std::min)(right(), other.right());
        const float bottomEdge = (std::min)(bottom(), other.bottom());
        if (rightEdge <= left || bottomEdge <= top) {
            return Rect{left, top, 0.0f, 0.0f};
        }
        return Rect{left, top, rightEdge - left, bottomEdge - top};
    }

    /// @brief 求两个矩形的并集包围盒。
    /// @param[in] other 待合并的矩形。
    /// @return 包围两个矩形的最小矩形。
    Rect united(const Rect& other) const noexcept {
        const float left = (std::min)(x, other.x);
        const float top = (std::min)(y, other.y);
        const float rightEdge = (std::max)(right(), other.right());
        const float bottomEdge = (std::max)(bottom(), other.bottom());
        return Rect{left, top, rightEdge - left, bottomEdge - top};
    }

    /// @brief 按位置与尺寸比较两个矩形。
    /// @param[in] other 待比较的矩形。
    /// @return 四个分量完全相等时为 `true`。
    friend bool operator==(const Rect&, const Rect&) = default;
};

/// @brief 四条独立的边宽：内边距、边框厚度、外边距。
struct Thickness {
    float left = 0.0f;   ///< 左边宽，单位 DIP。
    float top = 0.0f;    ///< 上边宽，单位 DIP。
    float right = 0.0f;  ///< 右边宽，单位 DIP。
    float bottom = 0.0f; ///< 下边宽，单位 DIP。

    /// @brief 四边取同一值。
    /// @param[in] value 边宽，单位 DIP。
    /// @return 四边相等的边宽。
    static constexpr Thickness all(float value) noexcept {
        return Thickness{value, value, value, value};
    }

    /// @brief 水平与垂直方向分别取相同值。
    /// @param[in] horizontal 左右边宽，单位 DIP。
    /// @param[in] vertical 上下边宽，单位 DIP。
    /// @return 对称边宽。
    static constexpr Thickness symmetric(float horizontal, float vertical) noexcept {
        return Thickness{horizontal, vertical, horizontal, vertical};
    }

    /// @brief 从尺寸中减去边宽。
    /// @param[in] size 原始尺寸，单位 DIP。
    /// @return 收缩后的尺寸；不会小于 0。
    Size shrink(Size size) const noexcept {
        return Size{(std::max)(size.width - (left + right), 0.0f),
                    (std::max)(size.height - (top + bottom), 0.0f)};
    }

    /// @brief 在尺寸上增加边宽。
    /// @param[in] size 原始尺寸，单位 DIP。
    /// @return 扩张后的尺寸。
    Size grow(Size size) const noexcept {
        return Size{size.width + left + right, size.height + top + bottom};
    }

    /// @brief 把矩形向内收缩，得到内边距盒。
    /// @param[in] rect 原始矩形，单位 DIP。
    /// @return 收缩后的矩形；宽高不会小于 0。
    Rect deflate(Rect rect) const noexcept {
        const Size size = shrink(Size{rect.width, rect.height});
        return Rect{rect.x + left, rect.y + top, size.width, size.height};
    }

    /// @brief 按四边宽度比较两个边宽。
    /// @param[in] other 待比较的边宽。
    /// @return 四边完全相等时为 `true`。
    friend bool operator==(const Thickness&, const Thickness&) = default;
};

/// @brief 从左上角起顺时针排列的四角半径。
struct CornerRadii {
    float topLeft = 0.0f;     ///< 左上角半径，单位 DIP。
    float topRight = 0.0f;    ///< 右上角半径，单位 DIP。
    float bottomRight = 0.0f; ///< 右下角半径，单位 DIP。
    float bottomLeft = 0.0f;  ///< 左下角半径，单位 DIP。

    /// @brief 四角取同一半径。
    /// @param[in] radius 圆角半径，单位 DIP。
    /// @return 四角相等的半径。
    static constexpr CornerRadii uniform(float radius) noexcept {
        return CornerRadii{radius, radius, radius, radius};
    }

    /// @brief 按四角半径比较两个值。
    /// @param[in] other 待比较的半径。
    /// @return 四角完全相等时为 `true`。
    friend bool operator==(const CornerRadii&, const CornerRadii&) = default;
};

/// @brief 四角过渡的平滑度：0 为圆弧，1 为连续曲率。
///
/// 由盒形 SDF 消费（S1.3）。
struct CornerSmoothing {
    float topLeft = 0.0f;     ///< 左上角平滑度，范围 0–1。
    float topRight = 0.0f;    ///< 右上角平滑度，范围 0–1。
    float bottomRight = 0.0f; ///< 右下角平滑度，范围 0–1。
    float bottomLeft = 0.0f;  ///< 左下角平滑度，范围 0–1。

    /// @brief 按四角平滑度比较两个值。
    /// @param[in] other 待比较的平滑度。
    /// @return 四角完全相等时为 `true`。
    friend bool operator==(const CornerSmoothing&, const CornerSmoothing&) = default;
};

/// @brief 四条独立的内缩量，例如形状相对布局盒收缩的距离。
struct EdgeInsets {
    float left = 0.0f;   ///< 左侧内缩，单位 DIP。
    float top = 0.0f;    ///< 顶部内缩，单位 DIP。
    float right = 0.0f;  ///< 右侧内缩，单位 DIP。
    float bottom = 0.0f; ///< 底部内缩，单位 DIP。

    /// @brief 按四边内缩量比较两个值。
    /// @param[in] other 待比较的内缩量。
    /// @return 四边完全相等时为 `true`。
    friend bool operator==(const EdgeInsets&, const EdgeInsets&) = default;
};

} // namespace jewel
