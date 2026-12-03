#pragma once

/// @file
/// @brief 字体面互斥锁的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

#include <mutex>

/// @brief 文本模块内部实现。
namespace jewel::detail {

/// @brief 整形器与光栅化器共用的进程级互斥锁。
///
/// HarfBuzz 通过 hb-ft 桥驱动 FreeType：整形一段文本会在 `FT_Face` 上加载字形，
/// 而光栅化会修改同一个 `FT_Face`，两者必须互斥。文本栈改为按字体面分配
/// 工作线程之前，所有触碰 `FT_Face` 的调用都要持有这把锁。
///
/// @return 进程内唯一的互斥锁。
/// @par 线程安全
/// 返回的锁可在任意线程加锁；调用方负责成对加锁与解锁。
inline std::mutex& faceMutex() {
    static std::mutex mutex;
    return mutex;
}

} // namespace jewel::detail
