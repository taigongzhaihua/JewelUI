#pragma once

/// @file
/// @brief 动画通道身份 `ChannelId`：一次动画究竟写到哪个属性的哪个子通道。
///
/// 调度器用它在启动新动画时找到"同一通道上的旧动画"并替换掉；它只是身份，不持有
/// 目标，也不做任何读写。

// MSVC 未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>

#include <jewel/core/export.hpp>

namespace jewel::anim {

/// @brief 动画通道的身份。
///
/// 由目标对象地址、通道键地址与子通道序号三部分组成。属性键在进程内是静态常量，
/// 因此"同一个对象的同一个属性"总得到同一个值；锚定变量用自身存储的地址当通道键；
/// 画刷子通道用 `sub` 区分。
///
/// @par 线程安全
/// 值类型，可跨线程复制与比较。
struct ChannelId {
    const void* owner = nullptr;    ///< 目标对象地址；空表示没有目标。
    const void* property = nullptr; ///< 通道键地址（属性键或锚定变量）；空表示没有目标。
    std::uint32_t sub = 0;          ///< 子通道序号；0 表示整属性。

    /// @brief 是否指向一个真实通道。
    /// @return 通道键地址非空时为 `true`。
    bool isValid() const noexcept { return property != nullptr; }

    /// @brief 比较两个通道身份。
    /// @param[in] other 待比较的身份。
    /// @return 三部分都相同时为 `true`。
    friend bool operator==(const ChannelId&, const ChannelId&) = default;
};

} // namespace jewel::anim
