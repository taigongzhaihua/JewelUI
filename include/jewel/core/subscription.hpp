#pragma once

/// @file
/// @brief 订阅句柄 `Subscription` 与订阅登记支撑。

// MSVC 在未开启 `/Zc:__cplusplus` 时把 `__cplusplus` 报告为 199711L，
// 因此优先用 `_MSVC_LANG` 判断语言标准。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>
#include <memory>

#include <jewel/core/export.hpp>

namespace jewel {

/// @brief 前向声明订阅句柄。
class Subscription;

/// @brief 属性、计算值与集合共用的订阅登记内部支撑。
namespace detail {

/// @brief 前向声明有值属性的共享核心。
/// @tparam T 属性值的类型。
template <class T>
class PropertyCore;

/// @brief 前向声明计算值的共享核心。
/// @tparam T 计算结果的类型。
template <class T>
class ComputedCore;

/// @brief 前向声明可观察集合的共享核心。
/// @tparam T 集合元素的类型。
template <class T>
class CollectionCore;

/// @brief 订阅表的持有者，让句柄比创建它的对象活得更久。
///
/// `Property`、`Computed` 与 `ObservableCollection` 通过实现本接口登记与撤销
/// 订阅。句柄只持有弱引用，因此订阅源先被销毁时句柄仍可安全析构，只是不再
/// 回调任何处理函数。
class JEWEL_API SubscriptionSource {
public:
    /// @brief 构造空订阅表。
    SubscriptionSource() noexcept = default;

    /// @brief 禁止复制：订阅表按对象身份登记。
    SubscriptionSource(const SubscriptionSource&) = delete;

    /// @brief 禁止复制赋值：订阅表按对象身份登记。
    SubscriptionSource& operator=(const SubscriptionSource&) = delete;

    /// @brief 销毁订阅表；引用它的句柄随之失效。
    virtual ~SubscriptionSource();

    /// @brief 撤销指定编号的订阅。
    ///
    /// 编号不存在时什么也不做，因此重复退订是安全的。
    /// @param[in] id 订阅编号。
    virtual void removeSubscription(std::uint64_t id) noexcept = 0;
};

/// @brief 把订阅编号绑定到持有它的订阅源。
/// @param[in] source 订阅源的弱引用，源销毁后返回的句柄不再激活。
/// @param[in] id 订阅编号。
/// @return 指向该订阅的句柄。
JEWEL_API Subscription subscribeTo(std::weak_ptr<SubscriptionSource> source,
                                   std::uint64_t id) noexcept;

} // namespace detail

/// @brief 订阅句柄：析构时自动退订，仅可移动。
///
/// 句柄由 `Property::subscribe()`、`Computed::subscribe()` 等订阅入口返回，
/// 内部只记录订阅源的弱引用与编号，移动成本为常数。
/// 源先于句柄销毁时句柄保持可析构，只是 `active()` 转为 `false`。
///
/// @par 生命周期
/// 句柄应比对应的回调活得更久；提前析构即提前退订。
/// @par 线程安全
/// 调用方负责同步；内部不加锁。
class JEWEL_API Subscription {
public:
    /// @brief 构造未绑定任何订阅源的句柄。
    Subscription() noexcept = default;

    /// @brief 禁止复制：同一订阅只能由一个句柄退订。
    Subscription(const Subscription&) = delete;

    /// @brief 禁止复制赋值：同一订阅只能由一个句柄退订。
    Subscription& operator=(const Subscription&) = delete;

    /// @brief 接管另一个句柄的订阅。
    ///
    /// 源句柄在移动后不再激活，析构时不会重复退订。
    /// @param[in,out] other 被移动的句柄。
    Subscription(Subscription&& other) noexcept;

    /// @brief 先退订当前订阅，再接管另一个句柄的订阅。
    /// @param[in,out] other 被移动的句柄。
    /// @return 本句柄的引用。
    Subscription& operator=(Subscription&& other) noexcept;

    /// @brief 注销订阅；源已销毁时只清空本地状态。
    ~Subscription();

    /// @brief 立即退订，可重复调用。
    void unsubscribe() noexcept;

    /// @brief 订阅是否仍然有效。
    /// @return 订阅源存活且尚未退订时为 `true`。
    bool active() const noexcept;

private:
    Subscription(std::weak_ptr<detail::SubscriptionSource> source, std::uint64_t id) noexcept;

    friend Subscription detail::subscribeTo(std::weak_ptr<detail::SubscriptionSource> source,
                                             std::uint64_t id) noexcept;

    std::weak_ptr<detail::SubscriptionSource> source_;
    std::uint64_t id_ = 0;
};

} // namespace jewel
