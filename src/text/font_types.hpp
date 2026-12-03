#pragma once

/// @file
/// @brief 文本模块共享的字体值类型的内部定义。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <jewel/text/font_family.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 已打开的字体面；定义在 `font_face.hpp`。
class FontFace;

/// @brief 字体面宣称的风格轴。
///
/// 通常来自字体自身的 OS/2 表。`FamilyFace` 只记录文件位置，风格轴在打开
/// 字体面时读取，因此这里不保存平台提示。
struct FaceStyleInfo {
    std::uint16_t weight = 400; ///< OS/2 字重，400 为正常。
    std::uint16_t width = 5; ///< OS/2 字宽档位，5 为正常。
    bool italic = false; ///< 字体本身为斜体时为 `true`。
    bool oblique = false; ///< 字体本身为倾斜体时为 `true`。

    /// @brief 比较四个风格轴是否完全一致。
    /// @param[in] lhs 左操作数。
    /// @param[in] rhs 右操作数。
    /// @return 四个轴都相等时为 `true`。
    friend bool operator==(const FaceStyleInfo& lhs, const FaceStyleInfo& rhs) noexcept {
        return lhs.weight == rhs.weight && lhs.width == rhs.width && lhs.italic == rhs.italic &&
               lhs.oblique == rhs.oblique;
    }
};

/// @brief 一个字族中的一个字体面文件。
///
/// 风格轴在打开字体面时才读取，因此这里不保存平台提示：回答覆盖率问题时本来
/// 就要打开字族的每个字体面，而 OS/2 表才是权威来源。
struct FamilyFace {
    /// @brief 内容缓存键；已安装字体为文件路径，内存注册的字体为内容哈希。
    std::string blobKey;
    std::string path; ///< 字体文件路径；内存注册的字体为空。
    std::uint32_t faceIndex = 0; ///< 字体集合中的面索引，单面文件为 0。
};

/// @brief 为一次字体请求选中的字体面，以及渲染方需要施加的合成样式。
struct ResolvedFace {
    std::shared_ptr<FontFace> face; ///< 选中的字体面；空表示没有可用的字体面。
    FontFamily family; ///< 提供该字体面的字族。
    FaceStyleInfo style; ///< 字体面报告的风格轴。
    bool syntheticBold = false; ///< 渲染时需要合成加粗。
    bool syntheticOblique = false; ///< 渲染时需要合成倾斜。

    /// @brief 判断是否选中了可用的字体面。
    /// @return 字体面非空时为 `true`。
    explicit operator bool() const noexcept { return face != nullptr; }
};

/// @brief 把两个哈希值混合成一个。
///
/// 混合结果跨运行稳定，打印布局缓存的黄金测试依赖这一点。
/// @param[in] seed 已累积的哈希值。
/// @param[in] value 待混入的哈希值。
/// @return 混合后的哈希值。
inline std::size_t hashCombine(std::size_t seed, std::size_t value) noexcept {
    // SplitMix64 的 64 位终混函数；常量取自该算法，不要按平台改小。
    seed ^= value + static_cast<std::size_t>(0x9E3779B97F4A7C15ULL) + (seed << 6) + (seed >> 2);
    return seed;
}

} // namespace jewel::detail
