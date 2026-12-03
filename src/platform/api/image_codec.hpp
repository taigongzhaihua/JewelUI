#pragma once

/// @file
/// @brief 图像解码的内部接口：统一输出 RGBA8 像素
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include <jewel/core/result.hpp>

/// @brief 平台抽象层：图像解码
namespace jewel::platform {

/// @brief 可直接上传的解码结果
///
/// 像素为 RGBA8、行优先紧密排列、直通（非预乘）alpha、sRGB 编码，后端无需再做
/// 格式转换。
struct ImageData {
    std::uint32_t width = 0;        ///< 像素宽度。
    std::uint32_t height = 0;       ///< 像素高度。
    std::vector<std::uint8_t> rgba; ///< 像素数据，长度恒为 `width * height * 4`。
};

/// @brief 从文件解码一张图像
///
/// 图形层始终看不到 WIC、libpng 等系统类型，换平台只需实现这两个函数。
/// @param[in] utf8Path 图像文件路径，UTF-8 编码。
/// @return 解码结果；文件不可读、格式不支持或数据损坏时返回平台错误。
Result<ImageData> decodeImageFromFile(std::string_view utf8Path);

/// @brief 从内存中的编码数据解码一张图像
/// @param[in] encoded 完整编码数据，只需在本次调用期间有效。
/// @return 解码结果；格式不支持或数据损坏时返回平台错误。
Result<ImageData> decodeImageFromMemory(std::span<const std::byte> encoded);

} // namespace jewel::platform
