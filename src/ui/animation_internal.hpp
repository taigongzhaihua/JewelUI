#pragma once

/// @file
/// @brief 控件状态层过渡的登记表：谁在动、什么时候动。
///
/// 控件在绘制时把目标对齐到当前交互状态（`Control::updateStateLayerTarget()`），
/// 需要过渡时登记自己；窗口按帧推进这份表，动画因此不依赖绘制被反复触发。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/ui/control.hpp>

/// @brief 状态层过渡的内部实现细节
namespace jewel::detail {

/// @brief 登记一个正在过渡的控件。
///
/// 重复登记只保留一份；句柄是弱引用，控件销毁后自动从表里消失。
/// @param[in] control 目标控件。
void registerStateLayerAnimation(Control& control);

/// @brief 推进表里所有控件，并让仍在过渡的控件重绘。
/// @param[in] deltaSeconds 距上一帧的秒数。
/// @return 仍有控件在过渡时为 `true`，窗口据此继续要下一帧。
bool advanceControlAnimations(float deltaSeconds);

/// @brief 是否还有控件在过渡。
/// @return 表非空时为 `true`。
bool hasActiveControlAnimations();

} // namespace jewel::detail
