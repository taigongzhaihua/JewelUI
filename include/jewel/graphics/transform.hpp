#pragma once

/// @file
/// @brief 2D 仿射变换 `Transform2D`、变换支点 `TransformOrigin` 与描边缩放模式。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <optional>

#include <jewel/graphics/geometry.hpp>

namespace jewel {

/// @brief 2D 仿射变换，采用列向量约定（`p' = M * p`）。
///
/// 矩阵布局：
///
/// @code
/// | m11 m21 dx |
/// | m12 m22 dy |
/// |  0   0  1  |
/// @endcode
///
/// 组合语义为 `A.then(B)` 先应用 A 再应用 B，因此
/// `A.then(B).transformPoint(p) == B.transformPoint(A.transformPoint(p))`；
/// 可视对象的世界变换是 `parent.world.then(local)`。
///
/// @par 线程安全
/// 值类型，可跨线程自由复制。
struct Transform2D {
    /// @brief 判定矩阵奇异的行列式阈值。
    ///
    /// 行列式绝对值不超过该值的矩阵按奇异处理。
    static constexpr float kSingularEpsilon = 1e-6f;

    float m11 = 1.0f; ///< x 轴缩放，默认 `1.0f`。
    float m12 = 0.0f; ///< y 对 x 的剪切分量，默认 `0.0f`。
    float m21 = 0.0f; ///< x 对 y 的剪切分量，默认 `0.0f`。
    float m22 = 1.0f; ///< y 轴缩放，默认 `1.0f`。
    float dx = 0.0f; ///< x 方向平移，单位 DIP，默认 `0.0f`。
    float dy = 0.0f; ///< y 方向平移，单位 DIP，默认 `0.0f`。

    /// @brief 构造单位变换。
    /// @return 不改变任何点的矩阵。
    static constexpr Transform2D identity() noexcept { return Transform2D{}; }

    /// @brief 构造平移变换。
    /// @param[in] delta 平移量，单位 DIP。
    /// @return 只含平移分量的矩阵。
    static constexpr Transform2D translation(Point delta) noexcept {
        return Transform2D{1.0f, 0.0f, 0.0f, 1.0f, delta.x, delta.y};
    }

    /// @brief 构造缩放变换。
    ///
    /// 负的缩放因子会镜像几何，并翻转轮廓的绕向。
    /// @param[in] sx x 轴缩放因子。
    /// @param[in] sy y 轴缩放因子。
    /// @return 只含缩放分量的矩阵。
    static constexpr Transform2D scale(float sx, float sy) noexcept {
        return Transform2D{sx, 0.0f, 0.0f, sy, 0.0f, 0.0f};
    }
    /// @brief 构造旋转变换。
    ///
    /// 角度为正时，在 y 轴向上的坐标系里逆时针旋转；布局坐标向下增长，
    /// 因此在屏幕上看起来是顺时针。
    /// @param[in] radians 旋转角，单位弧度。
    /// @return 只含旋转分量的矩阵。
    static Transform2D rotation(float radians);

    /// @brief 构造剪切变换。
    ///
    /// `kx` 依据 y 坐标剪切 x，`ky` 依据 x 坐标剪切 y。
    /// @param[in] kx x 方向的剪切系数。
    /// @param[in] ky y 方向的剪切系数。
    /// @return 只含剪切分量的矩阵。
    static constexpr Transform2D skew(float kx, float ky) noexcept {
        return Transform2D{1.0f, ky, kx, 1.0f, 0.0f, 0.0f};
    }

    /// @brief 构造镜像变换。
    /// @param[in] flipX 为 `true` 时沿 y 轴镜像 x 坐标。
    /// @param[in] flipY 为 `true` 时沿 x 轴镜像 y 坐标。
    /// @return 由两项选择组合出的缩放矩阵。
    static constexpr Transform2D reflection(bool flipX, bool flipY) noexcept {
        return scale(flipX ? -1.0f : 1.0f, flipY ? -1.0f : 1.0f);
    }

    /// @brief 把变换包在指定支点周围。
    ///
    /// 等价于 `translation(-pivot).then(transform).then(translation(pivot))`，
    /// 用于围绕非原点位置缩放或旋转。
    /// @param[in] pivot 支点，单位 DIP。
    /// @param[in] transform 以原点为中心应用的变换。
    /// @return 保持支点不动的组合矩阵。
    static Transform2D around(Point pivot, const Transform2D& transform);

    /// @brief 组合变换：先应用当前变换，再应用 `next`。
    /// @param[in] next 后应用的变换。
    /// @return 组合后的矩阵。
    Transform2D then(const Transform2D& next) const noexcept;

    /// @brief 矩阵的行列式。
    /// @return 行列式值；为 0 时矩阵奇异。
    float determinant() const noexcept { return m11 * m22 - m12 * m21; }

    /// @brief 矩阵是否可逆。
    ///
    /// 行列式绝对值不超过 `kSingularEpsilon` 即视为奇异；命中测试据此拒绝退化
    /// 的可视对象，而不是让后续计算产生无穷大。
    /// @return 可以安全求逆时为 `true`。
    bool isInvertible() const noexcept;

    /// @brief 求逆矩阵。
    /// @return 逆矩阵；矩阵奇异时为空。
    std::optional<Transform2D> inverse() const;

    /// @brief 变换一个点，含平移分量。
    /// @param[in] point 待变换的点，单位 DIP。
    /// @return 变换后的点，单位 DIP。
    Point transformPoint(Point point) const noexcept;

    /// @brief 变换一个方向向量，忽略平移。
    /// @param[in] vector 待变换的方向向量。
    /// @return 变换后的方向向量。
    Point transformVector(Point vector) const noexcept;

    /// @brief 变换矩形四个角后的轴对齐包围盒。
    ///
    /// 结果在旋转与剪切下是保守上界，不是变换后的精确轮廓。
    /// @param[in] rect 待变换的矩形，单位 DIP。
    /// @return 轴对齐包围盒，单位 DIP。
    Rect transformBounds(Rect rect) const noexcept;

    friend bool operator==(const Transform2D&, const Transform2D&) = default;
};

/// @brief 旋转、缩放与镜像的支点，用相对包围盒的归一化坐标表示。
///
/// 两个分量分别按包围盒宽度与高度插值：`0` 是左/上边界，`1` 是右/下边界。
struct TransformOrigin {
    Point normalized{0.5f, 0.5f}; ///< 支点的归一化坐标，默认 `(0.5, 0.5)` 即中心。

    /// @brief 取包围盒左上角的支点。
    /// @return 归一化坐标为 `(0, 0)` 的支点。
    static constexpr TransformOrigin topLeft() noexcept { return TransformOrigin{{0.0f, 0.0f}}; }

    /// @brief 取包围盒中心的支点。
    /// @return 归一化坐标为 `(0.5, 0.5)` 的支点。
    static constexpr TransformOrigin center() noexcept { return TransformOrigin{{0.5f, 0.5f}}; }

    /// @brief 取包围盒右下角的支点。
    /// @return 归一化坐标为 `(1, 1)` 的支点。
    static constexpr TransformOrigin bottomRight() noexcept {
        return TransformOrigin{{1.0f, 1.0f}};
    }

    /// @brief 以任意归一化坐标构造支点。
    /// @param[in] point 归一化坐标，分量通常取 0 到 1。
    /// @return 使用该坐标的支点。
    static constexpr TransformOrigin custom(Point point) noexcept { return TransformOrigin{point}; }

    /// @brief 把归一化支点解析为包围盒内的绝对坐标。
    /// @param[in] bounds 参照的包围盒，单位 DIP。
    /// @return 支点坐标，单位 DIP。
    Point resolve(const Rect& bounds) const noexcept {
        return Point{bounds.x + bounds.width * normalized.x,
                     bounds.y + bounds.height * normalized.y};
    }

    friend bool operator==(const TransformOrigin&, const TransformOrigin&) = default;
};

/// @brief 描边随几何缩放的方式。
enum class StrokeScaling {
    ScaleWithShape, ///< 默认；描边宽度与虚线长度随几何一起缩放。
    NonScaling, ///< 对应 SVG 的 `vector-effect="non-scaling-stroke"`，宽度保持 DIP。
};

} // namespace jewel
