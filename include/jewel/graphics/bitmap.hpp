#pragma once

/// @file
/// @brief 不可变解码位图 `Bitmap`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include <jewel/core/export.hpp>
#include <jewel/core/result.hpp>
#include <jewel/graphics/geometry.hpp>

namespace jewel {

/// @brief 不可变的解码位图：紧密排列的 RGBA8 像素，行优先。
///
/// 复制只共享像素缓冲，不复制像素。相等性与 `hash()` 按共享缓冲的身份比较，而不是
/// 逐像素比较内容，这正是纹理上传缓存需要的键。
///
/// @par 线程安全
/// 不可变，可跨线程共享。
class JEWEL_API Bitmap {
public:
    /// @brief 构造空位图。
    ///
    /// 空位图没有像素：`pixelSize()` 返回零尺寸，`pixels()` 返回空视图。
    Bitmap() noexcept = default;

    /// @brief 从像素数据构造位图。
    ///
    /// 宽高取整后校验；宽或高不大于 0，或缓冲区长度不等于 `width * height * 4`
    /// 字节时返回空位图。
    /// @param[in] pixelSize 像素尺寸，单位像素。
    /// @param[in] rgba 像素数据，按行优先、每像素 4 字节 RGBA 排列。
    /// @param[in] premultiplied 像素是否已预乘 alpha，默认 `false`。
    /// @return 新的位图；校验失败时为空位图。
    static Bitmap fromPixels(Size pixelSize, std::span<const std::uint8_t> rgba,
                             bool premultiplied = false);

    /// @brief 通过平台图像接口解码文件（Windows 使用 WIC）。
    ///
    /// 解码器藏在平台内部接口之后，其他平台可以接入自己的实现。支持的格式由平台
    /// 决定：PNG、JPEG、BMP、GIF（首帧）、TIFF，以及安装了编解码器时的 WebP。
    /// @param[in] path 文件路径，UTF-8 编码。
    /// @return 解码后的位图；读取失败、无法解码或结果为空时返回错误。
    static Result<Bitmap> loadFromFile(std::string_view path);

    /// @brief 从内存中的已编码数据解码图像。
    ///
    /// 与 `loadFromFile()` 共用平台解码器，格式支持范围相同。
    /// @param[in] encoded 已编码的图像字节。
    /// @return 解码后的位图；无法识别或结果为空时返回错误。
    static Result<Bitmap> decode(std::span<const std::byte> encoded);

    /// @brief 位图是否没有像素。
    /// @return 没有像素缓冲时为 `true`。
    bool isEmpty() const noexcept { return data_ == nullptr; }

    /// @brief 像素尺寸。
    /// @return 宽高，单位像素；空位图返回零尺寸。
    Size pixelSize() const noexcept;

    /// @brief 像素是否已预乘 alpha。
    /// @return 构造时标记为预乘时为 `true`；解码结果始终为直通 alpha。
    bool isPremultiplied() const noexcept;

    /// @brief 只读像素视图。
    /// @return 行优先的 RGBA8 字节序列；空位图返回空 span。
    std::span<const std::uint8_t> pixels() const noexcept;

    friend bool operator==(const Bitmap& lhs, const Bitmap& rhs) noexcept {
        return lhs.data_ == rhs.data_;
    }

    /// @brief 与相等性一致的身份哈希。
    ///
    /// 同一个共享缓冲总是得到同一个哈希，因此可直接作为纹理上传缓存的键。
    /// @return 共享缓冲身份的哈希值。
    std::size_t hash() const noexcept;

private:
    struct Data;
    std::shared_ptr<const Data> data_;
};

} // namespace jewel
