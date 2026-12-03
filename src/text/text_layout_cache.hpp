#pragma once

/// @file
/// @brief 布局缓存诊断与配置的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// 缓存本体位于 `text_layout.cpp`；这里只暴露测试与性能分析器使用的入口。

#include <cstddef>
#include <cstdint>

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 布局缓存的一次性统计快照。
struct LayoutCacheStats {
    std::uint64_t hits = 0;    ///< 命中次数，累计值。
    std::uint64_t misses = 0;  ///< 未命中次数，累计值。
    std::size_t entries = 0;   ///< 当前缓存的布局数量。
    std::size_t capacity = 0;  ///< 当前容量上限，单位为布局数量。
};

/// @brief 读取布局缓存的统计快照。
///
/// 所有计数在同一次取样中读取，彼此一致；取出后可能立即被其他线程改变。
/// @return 当前的命中、未命中、条目数与容量。
LayoutCacheStats layoutCacheStats();

/// @brief 清空全部缓存的布局，并把命中与未命中计数归零。
///
/// 已经交给调用方的布局仍然有效；清空只影响之后的查找。
void clearLayoutCache();

/// @brief 设置缓存容量上限。
///
/// 超出上限时缓存会逐出布局，已经交给调用方的布局仍然有效。
/// @param[in] capacity 容量上限，单位为布局数量；小于 1 时按 1 处理。
void setLayoutCacheCapacity(std::size_t capacity);

} // namespace jewel::detail
