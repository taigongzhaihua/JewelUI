#pragma once

/// @file
/// @brief 行为附加句柄 `BehaviorHandle`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/ref.hpp>

#include <cstdint>

namespace jewel {

/// @brief 控件基类的前向声明。
class Control;

/// @brief 行为内部访问入口。
namespace detail {
/// @brief 绕过 `private` 分离行为的访问器。
class BehaviorAccess;
}

/// @brief `Control::attach` 返回的所有权句柄（设计 05 §7.5）。
///
/// 句柄本身就是附加关系：销毁句柄即分离行为，控件先销毁则句柄失效。因此
/// 行为的生命周期跟随创建它的作用域，与 `Subscription` 跟随绑定一致。
///
/// @par 线程安全
/// 仅限控件所属线程。
/// @par 生命周期
/// 移动所有权；销毁时分离行为。
class JEWEL_API BehaviorHandle {
public:
    /// @brief 构造空句柄。
    BehaviorHandle() noexcept = default;

    /// @brief 禁止复制：一次附加只由一个句柄拥有。
    BehaviorHandle(const BehaviorHandle&) = delete;

    /// @brief 禁止复制赋值：一次附加只由一个句柄拥有。
    BehaviorHandle& operator=(const BehaviorHandle&) = delete;

    /// @brief 移动构造句柄。
    /// @param[in,out] other 源句柄；移动后为空。
    BehaviorHandle(BehaviorHandle&& other) noexcept;

    /// @brief 移动赋值句柄。
    /// @param[in,out] other 源句柄；移动后为空。
    /// @return 自身引用。
    BehaviorHandle& operator=(BehaviorHandle&& other) noexcept;

    /// @brief 分离行为（若仍附加且控件存活）。
    ~BehaviorHandle();

    /// @brief 判断句柄是否有效。
    /// @return 仍持有附加关系时为 `true`。
    bool isValid() const noexcept { return id_ != 0; }

    /// @brief 判断句柄是否有效。
    /// @return 仍持有附加关系时为 `true`。
    explicit operator bool() const noexcept { return isValid(); }

    /// @brief 附加关系标识。
    /// @return 标识；空句柄或已释放时返回 0。
    std::uint64_t id() const noexcept { return id_; }

    /// @brief 放弃所有权但不分离。
    ///
    /// 可把 `id()` 交给 `Control::detachById()`。
    /// @return 附加关系标识。
    std::uint64_t release() noexcept {
        const std::uint64_t id = id_;
        id_ = 0;
        control_.reset();
        return id;
    }

    /// @brief 比较两个句柄的附加标识。
    /// @param[in] lhs 左值。
    /// @param[in] rhs 右值。
    /// @return 标识相同为 `true`。
    friend bool operator==(const BehaviorHandle& lhs, const BehaviorHandle& rhs) noexcept {
        return lhs.id_ == rhs.id_;
    }

private:
    friend class Control;
    friend class detail::BehaviorAccess;

    BehaviorHandle(Control* control, std::uint64_t id) noexcept;

    WeakRef<Control> control_;
    std::uint64_t id_ = 0;
};

} // namespace jewel
