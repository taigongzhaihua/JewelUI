#pragma once

/// @file
/// @brief CPU 侧字形图集的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 图集按货架方式打包 8 位覆盖率/距离位图与 RGBA8 彩色位图；页面版本号变化时，
// 渲染方重新上传该页。

#include <jewel/core/result.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "text/rasterizer.hpp"

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 图集页面内的矩形，单位像素。
struct AtlasRect {
    std::uint32_t x = 0;      ///< 左边缘。
    std::uint32_t y = 0;      ///< 上边缘。
    std::uint32_t width = 0;  ///< 宽度。
    std::uint32_t height = 0; ///< 高度。
};

/// @brief 一次成功预留的结果：落在哪一页，以及页内位置。
struct AtlasAllocation {
    std::uint32_t page = 0; ///< 页面 id。
    AtlasRect rect;         ///< 预留区域，单位像素。
};

/// @brief 一个图集页面及其分配状态。
///
/// 页面 id 在进程内唯一；渲染方按 id 缓存已上传的页面，因此不同图集之间的 id
/// 也不得重复。
struct AtlasPage {
    std::uint32_t id = 0; ///< 进程内唯一的页面 id。
    GlyphFormat format = GlyphFormat::Alpha8; ///< 页内像素格式，整页一致。
    std::uint32_t width = 0; ///< 页面宽度，单位像素。
    std::uint32_t height = 0; ///< 页面高度，单位像素。
    std::uint64_t version = 0; ///< 内容版本，每次写入递增；渲染方据此重传。
    std::vector<std::uint8_t> pixels; ///< 紧密排列的行，每像素 1 或 4 字节。
    /// @brief 与 `version` 对应的不可变副本
    ///
    /// 场景快照按版本共享它，因此每帧只是复制一个指针；页面内容变化时才会重建。
    /// 由 `snapshotAtlasPage()` 惰性填写。
    mutable std::shared_ptr<const std::vector<std::uint8_t>> immutable;
    mutable std::uint64_t immutableVersion = 0; ///< `immutable` 对应的版本。
    std::uint32_t cursorY = 0; ///< 已分配到的行。
    std::uint32_t cursorX = 0; ///< 当前货架的空闲边缘。
    std::uint32_t shelfHeight = 0; ///< 当前货架的高度。
};

/// @brief 字形位图的 CPU 侧图集。
///
/// 页面内字形之间留一像素间隔，线性采样不会取到相邻字形的覆盖值。
///
/// @par 线程安全
/// 调用方负责同步；内部不加锁。`GlyphCache` 在自己的锁内使用图集。
class GlyphAtlas {
public:
    /// @brief 构造图集。
    /// @param[in] pageSize 方形页面的边长，单位像素。
    /// @param[in] maxPages 每种格式允许的页数上限；达到上限后由调用方负责逐出。
    explicit GlyphAtlas(std::uint32_t pageSize = 1024, std::uint32_t maxPages = 2);

    /// @brief 指定格式的每像素字节数。
    /// @param[in] format 像素格式。
    /// @return `Color` 为 4，其余格式为 1。
    static std::uint32_t bytesPerPixel(GlyphFormat format) noexcept;

    /// @brief 为 `width` × `height` 像素预留位置，需要时新建页面。
    /// @param[in] format 位图格式；页面按格式区分。
    /// @param[in] width 位图宽度，单位像素。
    /// @param[in] height 位图高度，单位像素。
    /// @return 预留结果；尺寸为零、大于一页或同格式页面全部放不下时返回错误。
    Result<AtlasAllocation> allocate(GlyphFormat format, std::uint32_t width, std::uint32_t height);

    /// @brief 把紧密排列的位图写入 `rect` 所在的页面。
    /// @param[in] page 目标页面 id。
    /// @param[in] rect 由 `allocate()` 返回的区域。
    /// @param[in] pixels 紧密排列的位图，至少为宽 × 高 × 每像素字节数。
    /// @return 成功时为空；页面不存在、区域越界或位图过小时返回错误。
    Result<void>
    write(std::uint32_t page, const AtlasRect& rect, std::span<const std::uint8_t> pixels);

    /// @brief 当前所有页面。
    /// @return 页面视图；下一次新建页面或 `clear()` 后失效。
    std::span<const AtlasPage> pages() const noexcept { return pages_; }

    /// @brief 按 id 查找页面。
    /// @param[in] id 页面 id。
    /// @return 页面指针；不存在时返回 `nullptr`。指针在下次新建页面或 `clear()` 后失效。
    const AtlasPage* page(std::uint32_t id) const noexcept;

    /// @brief 把页面重置为空以便复用。
    ///
    /// 版本号继续递增，渲染方会重传清空后的内容；`page` 不存在时不做任何事。
    /// @param[in] page 目标页面 id。
    void recycle(std::uint32_t page);

    /// @brief 每种格式的页数上限。
    /// @return 页数上限。
    std::uint32_t maxPages() const noexcept { return maxPages_; }

    /// @brief 方形页面的边长。
    /// @return 边长，单位像素。
    std::uint32_t pageSize() const noexcept { return pageSize_; }

    /// @brief 丢弃所有页面。
    ///
    /// 已交出的页面指针与页面视图全部失效。
    void clear();

private:
    std::uint32_t pageSize_;
    std::uint32_t maxPages_;
    std::vector<AtlasPage> pages_;
};

} // namespace jewel::detail
