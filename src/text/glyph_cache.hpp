#pragma once

/// @file
/// @brief 字形缓存的内部接口：请求到图集条目的映射。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 字形缓存把（字体面、字形、像素大小、子像素偏移、格式）请求转换为图集条目，
// 未命中时现场光栅化；图集写满时整页回收，页内条目随之失效。

#include <jewel/core/result.hpp>

#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "text/glyph_atlas.hpp"
#include "text/rasterizer.hpp"

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 已打开的字体面；定义在 `font_face.hpp`。
class FontFace;

/// @brief 缓存字形的身份。
///
/// 像素大小与子像素偏移都量化到 1/4 像素：缓存因此保持较小，同时仍能平滑地
/// 摆放字形。`face` 只保存字体面的地址，调用方必须保证该地址在条目存活期间
/// 不被销毁，也不被另一个字体面复用。
struct GlyphKey {
    const FontFace* face = nullptr; ///< 字体面身份，仅比较不解引用；字体面须比条目存活更久。
    std::uint32_t glyphId = 0; ///< 字形索引。
    std::uint16_t pixelSizeQuarter = 0; ///< 像素大小的量化值，单位为 1/4 像素。
    std::uint8_t subpixelX = 0; ///< 水平子像素档位，取值 0 到 3。
    std::uint8_t subpixelY = 0; ///< 垂直子像素档位，取值 0 到 3。
    GlyphFormat format = GlyphFormat::Alpha8; ///< 请求的位图格式。

    /// @brief 比较两个键的全部字段。
    friend bool operator==(const GlyphKey&, const GlyphKey&) = default;
};

/// @brief `GlyphKey` 的哈希函数。
struct GlyphKeyHash {
    /// @brief 计算键的哈希值。
    /// @param[in] key 待哈希的键。
    /// @return 与 `operator==` 一致的哈希值。
    std::size_t operator()(const GlyphKey& key) const noexcept;
};

/// @brief 字形在图集中的位置与摆放方式。
///
/// 偏移以设备像素为单位，相对笔位，y 轴向下。
struct GlyphEntry {
    std::uint32_t page = 0; ///< 所在页面 id。
    AtlasRect rect; ///< 页内区域，单位像素。
    std::uint32_t width = 0; ///< 位图宽度，单位像素。
    std::uint32_t height = 0; ///< 位图高度，单位像素。
    std::int32_t left = 0; ///< 位图左边缘相对笔位的水平偏移，单位像素。
    std::int32_t top = 0; ///< 位图上边缘相对笔位的垂直偏移，单位像素。
    GlyphFormat format = GlyphFormat::Alpha8; ///< 实际产生的格式，可能与请求不同。
    float pixelSize = 0.0f; ///< 位图光栅化时使用的像素大小，供调用方缩放四边形。
    std::uint64_t lastUsedFrame = 0; ///< 最后一次命中的帧号。
};

/// @brief 线程安全的字形缓存。
///
/// UI 线程与布局线程可以并发请求字形；返回值是条目副本，页面被回收后依然
/// 可读，但其中的 `page` 与 `rect` 不再指向有效像素。
class GlyphCache {
public:
    /// @brief 构造缓存。
    /// @param[in] pageSize 方形图集页面的边长，单位像素。
    /// @param[in] maxPages 每种格式允许的页数上限。
    explicit GlyphCache(std::uint32_t pageSize = 1024, std::uint32_t maxPages = 2);

    /// @brief 销毁缓存并释放图集页面。
    ~GlyphCache();

    /// @brief 禁止复制：缓存独占图集与内部同步状态。
    GlyphCache(const GlyphCache&) = delete;

    /// @brief 禁止复制赋值：缓存独占图集与内部同步状态。
    GlyphCache& operator=(const GlyphCache&) = delete;

    /// @brief 把一次字形请求整理成规范的缓存键。
    ///
    /// 像素大小与子像素偏移按 1/4 像素量化；小于一定阈值的字号会吸附到像素
    /// 网格，避免细笔画被拆到两列。
    /// @param[in] face 字体面；为空时键中的 `face` 也为空。
    /// @param[in] glyphId 字形索引。
    /// @param[in] pixelSize 像素大小，单位为设备像素。
    /// @param[in] format 请求的位图格式。
    /// @param[in] subpixelX 水平子像素偏移，单位像素，取小数部分。
    /// @param[in] subpixelY 垂直子像素偏移，单位像素，取小数部分。
    /// @return 规范化后的缓存键。
    static GlyphKey makeKey(const std::shared_ptr<FontFace>& face,
                            std::uint32_t glyphId,
                            float pixelSize,
                            GlyphFormat format,
                            float subpixelX,
                            float subpixelY);

    /// @brief 取得键对应的条目，未命中时光栅化并写入图集。
    ///
    /// 返回值是条目副本，调用方可以长期保存；需要采样图集时才依赖 `page`。
    /// @param[in] face 字体面，必须已成功打开。
    /// @param[in] glyphId 字形索引。
    /// @param[in] pixelSize 像素大小，单位为设备像素。
    /// @param[in] format 请求的位图格式；字体不支持时条目记录实际格式。
    /// @param[in] subpixelX 水平子像素偏移，单位像素。
    /// @param[in] subpixelY 垂直子像素偏移，单位像素。
    /// @return 字形条目；`face` 为空或光栅化失败时返回错误。
    /// @post 需要时会回收一页旧图集，被回收页面上的条目不再有效。
    Result<GlyphEntry> acquire(const std::shared_ptr<FontFace>& face,
                               std::uint32_t glyphId,
                               float pixelSize,
                               GlyphFormat format,
                               float subpixelX = 0.0f,
                               float subpixelY = 0.0f);

    /// @brief 标记一帧的开始。
    ///
    /// 之后命中的条目都记为该帧使用，页面回收据此判断新旧。
    /// @param[in] frame 帧号，必须单调递增。
    void beginFrame(std::uint64_t frame);

    /// @brief 推进内部的 LRU 帧号并标记新一帧开始。
    ///
    /// 一份图集被多个使用方（多个窗口）共用时，帧号必须是**同一个**时钟：各用各的计数器
    /// 会互相"倒退"，把别的窗口正在用的页面判成最旧而回收掉。
    /// @return 推进后的帧号。
    std::uint64_t tickFrame();

    /// @brief 当前帧号。
    /// @return 最近一次 `beginFrame()` 设置的帧号；从未设置时为 0。
    std::uint64_t frame() const;

    /// @brief 只读访问内部图集。
    ///
    /// 不做同步；调用方必须保证没有其他线程同时修改该缓存。
    /// @return 图集引用；生命周期与缓存相同。
    const GlyphAtlas& atlas() const noexcept { return atlas_; }

    /// @brief 读写访问内部图集。
    ///
    /// 不做同步；调用方必须保证没有其他线程同时使用该缓存。
    /// @return 图集引用；生命周期与缓存相同。
    GlyphAtlas& atlas() noexcept { return atlas_; }

    /// @brief 当前缓存的字形条目数。
    /// @return 条目数量。
    std::size_t entryCount() const;

    /// @brief 当前已分配的图集页面数。
    /// @return 页面数量。
    std::size_t pageCount() const;

    /// @brief 累计光栅化次数，即未命中数。
    /// @return 未命中次数。
    std::uint64_t missCount() const;

    /// @brief 设置 SDF 扩散范围。
    ///
    /// 只影响之后的请求；已缓存的条目保持原样。
    /// @param[in] spread 扩散范围，单位像素；FreeType 会钳制到支持的范围。
    void setSdfSpread(std::uint8_t spread);

    /// @brief 当前的 SDF 扩散范围。
    /// @return 扩散范围，单位像素。
    std::uint8_t sdfSpread() const;

    /// @brief 清空条目与图集。
    ///
    /// 已返回的条目副本仍然可读，但其中的页面信息全部失效。
    void clear();

private:
    /// @brief 回收最久未使用的页面并删除其条目。
    /// @return 回收了页面时为 `true`；没有可回收的页面时返回 `false`。
    bool evictPage();

    mutable std::mutex mutex_;
    std::unordered_map<GlyphKey, GlyphEntry, GlyphKeyHash> entries_;
    GlyphAtlas atlas_;
    Rasterizer rasterizer_;
    std::uint64_t frame_ = 0;
    std::uint64_t misses_ = 0;
    std::uint8_t sdfSpread_ = kDefaultSdfSpread;
};

} // namespace jewel::detail
