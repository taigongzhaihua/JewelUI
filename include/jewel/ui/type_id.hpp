#pragma once

/// @file
/// @brief 进程内稳定的类型标识 `TypeId`。

// MSVC 未启用 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstddef>

namespace jewel {

/// @brief 一个类型的标识，在整个进程内稳定。
///
/// 标识取自每类型静态变量的地址，因此比较两个 `TypeId` 就是比较指针，
/// 不涉及 RTTI 或类型注册表。`Widget::typeId()` 负责发放标识；
/// 通过 `typeIdOf<Self>()` 声明的类会得到独有的标识。
/// 属性键对值类型使用同一套机制。
///
/// @par 生命周期
/// 标识指向静态存储，整个进程内有效。
/// @par 线程安全
/// 线程安全。
class TypeId {
public:
    /// @brief 构造无效标识。
    constexpr TypeId() noexcept = default;

    /// @brief 以原始标签构造标识。
    /// @param[in] tag 类型标签，通常取自每类型静态变量的地址。
    constexpr explicit TypeId(const void* tag) noexcept : tag_(tag) {}

    /// @brief 标识是否有效。
    /// @return 持有标签时为 `true`。
    bool isValid() const noexcept { return tag_ != nullptr; }

    /// @brief 原始标签，供诊断与映射使用。
    /// @return 标签指针；只有相等比较有意义。
    const void* tag() const noexcept { return tag_; }

    friend bool operator==(TypeId, TypeId) noexcept = default;

    /// @brief 哈希值，供以 `TypeId` 为键的容器使用。
    /// @return 标签指针的数值。
    std::size_t hash() const noexcept { return reinterpret_cast<std::size_t>(tag_); }

private:
    const void* tag_ = nullptr;
};

} // namespace jewel
