#pragma once

/// @file
/// @brief 范围型控件（进度条、圆环、滑杆）共用的夹取与归一化。
///
/// 三个控件的取值范围语义完全一样：范围永不倒挂、写入一律夹进去、比例在范围为空时算 0。
/// 语义只有这一份实现，控件只保留自己的属性键与失效路径。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <algorithm>
#include <cmath>

namespace jewel::detail {

/// @brief 把取值夹进范围。
/// @param[in] value 待夹取的取值。
/// @param[in] minimum 范围下界。
/// @param[in] maximum 范围上界；调用者保证不小于 `minimum`。
/// @return 夹取后的取值。
inline float clampToRange(float value, float minimum, float maximum) noexcept {
    return (std::clamp)(value, minimum, maximum);
}

/// @brief 已完成比例。
/// @param[in] value 当前取值。
/// @param[in] minimum 范围下界。
/// @param[in] maximum 范围上界。
/// @return 0..1；范围长度为 0 时返回 0（没有"完成百分之几"可言）。
inline float normalizedProgress(float value, float minimum, float maximum) noexcept {
    const float span = maximum - minimum;
    if (!(span > 0.0f)) {
        return 0.0f;
    }
    return (std::clamp)((value - minimum) / span, 0.0f, 1.0f);
}

/// @brief 写范围下界：下界抬过上界时把上界一并抬起来。
///
/// 范围因此永远不倒挂，之后每一步都不用再判一次。
/// @param[in,out] minimum 范围下界。
/// @param[in,out] maximum 范围上界。
/// @param[in] value 新的下界。
inline void writeRangeMinimum(float& minimum, float& maximum, float value) noexcept {
    minimum = value;
    if (maximum < minimum) {
        maximum = minimum;
    }
}

/// @brief 写范围上界：上界写到下界之下时按"范围为空"处理。
///
/// 不把下界一起拉下来——那会让写错一个数连带改动另一个属性，声明式写法的结果更难预料。
/// @param[in] minimum 范围下界。
/// @param[in,out] maximum 范围上界。
/// @param[in] value 新的上界。
inline void writeRangeMaximum(float minimum, float& maximum, float value) noexcept {
    maximum = (std::max)(value, minimum);
}

} // namespace jewel::detail
