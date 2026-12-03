#pragma once

/// @file
/// @brief 平台抽象层的显示信息与 DPI 换算
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 平台层与其他模块共用同一套几何量：位置、尺寸与矩形都取自基础模块，
// 单位均为 DIP。

#include <jewel/core/geometry.hpp>

#include <cmath>
#include <string>

/// @brief 平台抽象层：显示器信息、DPI 换算与像素取整
namespace jewel::platform {

/// @brief 100% 缩放的参考 DPI，所有 `dpiScale` 都相对它取值
inline constexpr float kReferenceDpi = 96.0f;

/// @brief 一块显示器的信息快照
struct DisplayInfo {
    Rect workArea;         ///< 可用工作区，单位 DIP。
    float dpiScale = 1.0f; ///< 设备像素与 DIP 的比值，96 DPI 时为 1。
    bool hdr = false;      ///< 显示器是否以 HDR 输出。
    std::string name;      ///< 显示器名称，用于日志与诊断。
};

/// @brief 把设备像素换算为 DIP
///
/// `dpiScale` 非正时按 1 处理并原样返回像素值，DPI 尚未初始化的窗口也能继续工作。
/// @param[in] pixels 设备像素值。
/// @param[in] dpiScale 设备像素与 DIP 的比值。
/// @return 对应的 DIP 长度。
inline float pixelsToDip(float pixels, float dpiScale) noexcept {
    return dpiScale > 0.0f ? pixels / dpiScale : pixels;
}

/// @brief 把 DIP 长度四舍五入到最近的设备像素
///
/// 窗口尺寸统一按该约定取整，调用方才能得到与后端一致的像素尺寸。
/// @param[in] dip 待换算的长度，单位 DIP。
/// @param[in] dpiScale 设备像素与 DIP 的比值，非正时按 1 处理。
/// @return 取整后的设备像素数。
inline int dipToPixels(float dip, float dpiScale) noexcept {
    const float scaled = dpiScale > 0.0f ? dip * dpiScale : dip;
    return static_cast<int>(std::lround(scaled));
}

} // namespace jewel::platform
