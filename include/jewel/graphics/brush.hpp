#pragma once

/// @file
/// @brief 类型擦除画刷 `Brush`、画刷种类 `BrushType` 与边缘采样方式 `EdgeMode`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>
#include <memory>
#include <optional>

#include <jewel/core/export.hpp>
#include <jewel/graphics/color.hpp>
#include <jewel/graphics/transform.hpp>

namespace jewel {

/// @brief 前向声明纯色画刷 `SolidBrush`。
struct SolidBrush;

/// @brief 前向声明线性渐变画刷 `LinearGradientBrush`。
struct LinearGradientBrush;

/// @brief 前向声明径向渐变画刷 `RadialGradientBrush`。
struct RadialGradientBrush;

/// @brief 前向声明扫掠渐变画刷 `SweepGradientBrush`。
struct SweepGradientBrush;

/// @brief 前向声明图像画刷 `ImageBrush`。
struct ImageBrush;

/// @brief 前向声明背景模糊画刷 `BlurBrush`。
struct BlurBrush;

/// @brief 前向声明亚克力材质画刷 `AcrylicBrush`。
struct AcrylicBrush;

/// @brief 背景画刷在源内容边缘处的采样方式。
enum class EdgeMode {
    Clamp,  ///< 超出边缘时重复最近的边缘像素。
    Mirror, ///< 超出边缘时按镜像方式重复。
    Wrap    ///< 超出边缘时循环重复。
};

/// @brief `Brush` 承载的画刷种类，与各具体画刷结构体一一对应。
enum class BrushType {
    None,    ///< 空画刷，完全透明。
    Solid,   ///< 纯色 `SolidBrush`。
    Linear,  ///< 线性渐变 `LinearGradientBrush`。
    Radial,  ///< 径向渐变 `RadialGradientBrush`。
    Sweep,   ///< 扫掠渐变 `SweepGradientBrush`。
    Image,   ///< 图像 `ImageBrush`。
    Blur,    ///< 背景模糊 `BlurBrush`。
    Acrylic  ///< 亚克力材质 `AcrylicBrush`。
};

/// @brief 不可变的类型擦除画刷。
///
/// 所有绘制入口都只接受 `Brush`：没有 API 直接接受 `Color` 或 `Bitmap`，因此新增
/// 画刷种类不会改变任何签名。具体画刷结构体（`SolidBrush`、`ImageBrush` 等）通过
/// 隐式转换得到 `Brush`。
///
/// 复制只共享载荷，代价很小。相等性与 `hash()` 按内容比较，因此 `Brush` 可以直接
/// 作为材质缓存键。
///
/// @par 线程安全
/// 不可变，可跨线程共享。
/// @par 生命周期
/// `asXxx()` 返回的指针指向画刷内部的共享载荷，在画刷本身销毁前有效。
class JEWEL_API Brush {
public:
    /// @brief 构造空画刷，即完全透明、不绘制任何内容。
    Brush() noexcept = default;

    /// @brief 空画刷，等价于默认构造。
    /// @return 完全透明、不绘制任何内容的画刷。
    static Brush none() noexcept { return Brush{}; }

    /// @brief 画刷是否为空。
    /// @return 不绘制任何内容时为 `true`。
    bool isNone() const noexcept { return data_ == nullptr; }

    /// @brief 画刷种类。
    /// @return 载荷的种类；空画刷返回 `BrushType::None`。
    BrushType type() const noexcept;

    /// @brief 在线性空间额外乘上不透明度。
    ///
    /// 逐次调用会连乘并裁剪到 0 到 1；传入 `1.0f` 时原样返回。空画刷不受影响。
    /// @param[in] opacity 额外的不透明度，取值 0 到 1。
    /// @return 不透明度更新后的画刷副本。
    Brush withOpacity(float opacity) const;

    /// @brief 在画刷自身变换之上叠加一个变换。
    ///
    /// `transform` 作用于画刷被绘制所在的空间。纯色与背景画刷（模糊、亚克力）
    /// 没有独立坐标空间，原样返回。
    /// @param[in] transform 叠加在画刷变换之后的变换。
    /// @return 变换更新后的画刷副本。
    Brush transformed(const Transform2D& transform) const;

    /// @brief 画刷自身的变换。
    ///
    /// 纯色与背景画刷（模糊、亚克力）没有独立坐标空间，返回 `std::nullopt`。
    /// 动画的 `BrushTarget::transform()` 用它读取当前值，从而写入绝对变换而不是
    /// 逐帧累乘。
    /// @return 画刷变换；没有独立坐标空间时为空。
    std::optional<Transform2D> brushTransform() const;

    /// @brief 替换画刷自身的变换（而不是叠加）。
    ///
    /// 纯色与背景画刷忽略该调用，原样返回。需要叠加时用 `transformed()`。
    /// @param[in] transform 新的画刷变换。
    /// @return 变换被替换后的画刷副本。
    Brush withTransform(const Transform2D& transform) const;

    /// @brief 替换画刷的统一不透明度（而不是相乘）。
    ///
    /// 动画写入绝对不透明度时必须用它：`withOpacity()` 是乘数，反复写入会累积误差，
    /// 也无法从 0 恢复到 1。
    /// @param[in] opacity 新的不透明度，取值 0 到 1，越界被截断。
    /// @return 不透明度被替换后的画刷副本；空画刷原样返回。
    Brush withOpacityValue(float opacity) const;

    /// @brief 画刷的统一不透明度乘数。
    /// @return 叠加在载荷各 alpha 之上的不透明度，取值 0 到 1；空画刷返回 `1.0f`。
    float opacity() const noexcept;

    /// @brief 画刷在只能显示一种颜色时折叠成的颜色。
    ///
    /// 纯色返回自身颜色；渐变返回第一个停靠点的颜色；需要绑定资源的画刷
    /// （`ImageBrush`、`BlurBrush`、`AcrylicBrush`）与空画刷没有单色投影。
    /// 画刷自身的不透明度不参与折叠，需要时由调用方乘入。
    /// @return 单色投影；没有可用的单色时为 `std::nullopt`。
    std::optional<Color> flatColor() const;

    /// @brief 取纯色载荷。
    /// @return 纯色载荷指针；画刷不是纯色时为 `nullptr`。
    const SolidBrush* asSolid() const noexcept;

    /// @brief 取线性渐变载荷。
    /// @return 载荷指针；画刷不是线性渐变时为 `nullptr`。
    const LinearGradientBrush* asLinearGradient() const noexcept;

    /// @brief 取径向渐变载荷。
    /// @return 载荷指针；画刷不是径向渐变时为 `nullptr`。
    const RadialGradientBrush* asRadialGradient() const noexcept;

    /// @brief 取扫掠渐变载荷。
    /// @return 载荷指针；画刷不是扫掠渐变时为 `nullptr`。
    const SweepGradientBrush* asSweepGradient() const noexcept;

    /// @brief 取图像载荷。
    /// @return 载荷指针；画刷不是图像时为 `nullptr`。
    const ImageBrush* asImage() const noexcept;

    /// @brief 取背景模糊载荷。
    /// @return 载荷指针；画刷不是背景模糊时为 `nullptr`。
    const BlurBrush* asBlur() const noexcept;

    /// @brief 取亚克力材质载荷。
    /// @return 载荷指针；画刷不是亚克力材质时为 `nullptr`。
    const AcrylicBrush* asAcrylic() const noexcept;

    /// @brief 画刷是否带有不可逆的变换。
    ///
    /// 渐变与图像画刷的变换退化（行列式绝对值不超过 `Transform2D::kSingularEpsilon`）
    /// 时为 `true`，渲染器会把这类画刷回退为纯色。
    /// @return 变换不可逆时为 `true`。
    bool hasDegenerateTransform() const noexcept;

    friend bool operator==(const Brush& lhs, const Brush& rhs) noexcept;
    friend bool operator!=(const Brush& lhs, const Brush& rhs) noexcept { return !(lhs == rhs); }

    /// @brief 与相等性一致的内容哈希。
    ///
    /// 覆盖不透明度与载荷的全部字段，可直接作为材质或管线缓存的键。
    /// @return 哈希值；空画刷返回 `0`。
    std::size_t hash() const noexcept;

private:
    struct Data;
    explicit Brush(std::shared_ptr<const Data> data) noexcept : data_(std::move(data)) {}

    static Brush fromSolid(SolidBrush brush);
    static Brush fromLinear(LinearGradientBrush brush);
    static Brush fromRadial(RadialGradientBrush brush);
    static Brush fromSweep(SweepGradientBrush brush);
    static Brush fromImage(ImageBrush brush);
    static Brush fromBlur(BlurBrush brush);
    static Brush fromAcrylic(AcrylicBrush brush);

    std::shared_ptr<const Data> data_;

    friend struct SolidBrush;
    friend struct LinearGradientBrush;
    friend struct RadialGradientBrush;
    friend struct SweepGradientBrush;
    friend struct ImageBrush;
    friend struct BlurBrush;
    friend struct AcrylicBrush;
};

} // namespace jewel
