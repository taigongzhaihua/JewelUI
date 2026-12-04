#pragma once

/// @file
/// @brief 路径结果的内部缓存：布尔运算与 SDF 烘焙共用的 LRU。
///
/// 路径是不可变值，同样的输入必然得到同样的结果，因此可以按内容哈希缓存。条目数量
/// 有上限，淘汰最久未用的条目，避免长时间运行时无界增长。
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <cstddef>
#include <optional>

#include <jewel/graphics/path.hpp>
#include <jewel/graphics/shape.hpp>

namespace jewel::detail {

/// @brief 查找缓存的布尔结果。
///
/// 哈希只用于定位，命中后仍按 `operator==` 比对两个操作数，因此哈希冲突不会返回
/// 错误的结果。
/// @param[in] a 左操作数。
/// @param[in] b 右操作数。
/// @param[in] op 运算种类。
/// @return 缓存的结果；未命中返回空。
std::optional<Path> lookupBoolean(const Path& a, const Path& b, BooleanOp op);

/// @brief 记录一个布尔结果，并把该条目移到最近使用的位置。
/// @param[in] a 左操作数。
/// @param[in] b 右操作数。
/// @param[in] op 运算种类。
/// @param[in] result 运算结果。
void storeBoolean(const Path& a, const Path& b, BooleanOp op, const Path& result);

/// @brief 清空缓存，用于测试与内存压力。
void clearPathCache() noexcept;

/// @brief 当前缓存的条目数。
/// @return 条目数量，不大于容量。
std::size_t pathCacheSize() noexcept;

} // namespace jewel::detail
