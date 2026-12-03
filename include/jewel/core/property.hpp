#pragma once

/// @file
/// @brief 可观察值 `Property<T>`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <concepts>
#include <functional>
#include <memory>
#include <utility>

#include <jewel/core/detail/property_core.hpp>
#include <jewel/core/subscription.hpp>

namespace jewel {

/// @brief 可观察值的前向声明。
/// @tparam T 值类型。
template <class T>
class Property;

/// @brief 属性内部访问入口。
namespace detail {

/// @brief 取得属性底层存储的访问器。
struct PropertyAccess;

} // namespace detail

/// @brief 可从任意线程读写并可订阅的可观察值。
///
/// 通知在写入线程上同步执行；回调抛出的异常通过未处理异常钩子报告，
/// 不会向写入方传播。属性具有稳定身份，不可复制也不可移动。
///
/// @tparam T 值类型；需要按值比较时提供 `operator==`。
/// @par 线程安全
/// 读写与订阅均线程安全；通知按写入顺序在写入线程派发。
/// @par 生命周期
/// 属性拥有自己的存储；订阅者在属性销毁前有效。
template <class T>
class Property {
public:
    /// @brief 属性值的类型。
    using value_type = T;

    /// @brief 构造默认初始化的属性。
    Property() requires std::default_initializable<T>
        : core_(std::make_shared<detail::PropertyCore<T>>(T{})) {}

    /// @brief 以给定初值构造属性。
    /// @param[in] initial 属性初值。
    explicit Property(T initial)
        : core_(std::make_shared<detail::PropertyCore<T>>(std::move(initial))) {}

    /// @brief 禁止复制：属性身份与订阅不可复制。
    Property(const Property&) = delete;

    /// @brief 禁止复制赋值：属性身份与订阅不可复制。
    Property& operator=(const Property&) = delete;

    /// @brief 禁止移动：订阅者持有原地址。
    Property(Property&&) = delete;

    /// @brief 禁止移动赋值：订阅者持有原地址。
    Property& operator=(Property&&) = delete;

    /// @brief 销毁属性并结束全部订阅。
    ~Property() = default;

    /// @brief 读取当前值的快照。
    /// @return 当前值。
    /// @par 线程安全
    /// 可在任意线程调用。
    T get() const { return core_->get(); }

    /// @brief 写入新值，仅在值变化时通知。
    /// @param[in] value 新值。
    void set(T value) { core_->set(std::move(value), false); }

    /// @brief 写入新值并始终通知。
    /// @param[in] value 新值。
    void setAlways(T value) { core_->set(std::move(value), true); }

    /// @brief 写入新值，语义与 `set()` 相同。
    /// @param[in] value 新值。
    /// @return 属性自身，便于链式调用。
    Property& operator=(T value) {
        set(std::move(value));
        return *this;
    }

    /// @brief 订阅值变更。
    /// @param[in] handler 收到新值的处理函数。
    /// @return 订阅句柄，销毁即取消订阅。
    [[nodiscard]] Subscription subscribe(std::function<void(const T&)> handler) {
        return core_->subscribe(std::move(handler));
    }

    /// @brief 订阅值变更并同时收到旧值。
    /// @param[in] handler 收到旧值与新值的处理函数。
    /// @return 订阅句柄，销毁即取消订阅。
    [[nodiscard]] Subscription subscribeChanged(
        std::function<void(const T& previous, const T& current)> handler) {
        return core_->subscribeChanged(std::move(handler));
    }

    /// @brief 判断当前值是否等于候选值。
    ///
    /// 值类型没有 `operator==` 时始终返回 `false`。
    /// @param[in] candidate 待比较的值。
    /// @return 相等时为 `true`。
    bool equals(const T& candidate) const { return core_->equals(candidate); }

private:
    friend struct detail::PropertyAccess;

    std::shared_ptr<detail::PropertyCore<T>> core_;
};

namespace detail {

/// @brief 属性内部访问入口。
struct PropertyAccess {
    /// @brief 取得属性底层存储的弱引用。
    /// @tparam T 属性值类型。
    /// @param[in] property 目标属性。
    /// @return 底层存储的弱引用；属性销毁后失效。
    template <class T>
    static std::weak_ptr<PropertyCore<T>> core(const Property<T>& property) noexcept {
        return property.core_;
    }
};

} // namespace detail

} // namespace jewel
