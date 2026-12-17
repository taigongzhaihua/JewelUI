#pragma once

/// @file
/// @brief 绑定到调度器线程的对象基类 `DispatcherObject`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/dispatcher.hpp>
#include <jewel/core/object.hpp>

namespace jewel {

/// @brief 绑定到调度器线程的对象基类。
///
/// 除非另有说明，公开成员只能从所属线程访问。最后一个引用必须在所属线程
/// 释放，调试构建会对此断言；调度器必须比它创建的对象存活更久。
///
/// 分离对象（`isAttached()` 为 `false`）没有所属线程：声明式构建器用该模式
/// 在没有调度器时记录属性，协调后的控件则始终以附加状态创建。分离状态下
/// `checkAccess()` 返回 `false`，`verifyAccess()` 不触发断言。
///
/// @par 生命周期
/// 由 `Ref<T>` 持有；销毁前必须保证 `Dispatcher` 仍然存活。
class JEWEL_API DispatcherObject : public Object {
public:
    /// @brief 销毁对象；必须在所属线程释放最后一个引用。
    ~DispatcherObject() override;

    /// @brief 所属调度器。
    /// @return 调度器引用；分离对象不得调用。
    Dispatcher& dispatcher() const noexcept;

    /// @brief 判断对象是否已附加到调度器。
    /// @return 未挂载的构建器返回 `false`。
    bool isAttached() const noexcept { return dispatcher_ != nullptr; }

    /// @brief 判断当前线程是否为所属线程。
    /// @return 已附加且当前线程为所属线程时返回 `true`；分离对象返回 `false`。
    bool checkAccess() const noexcept;

    /// @brief 校验当前线程是否为所属线程。
    ///
    /// 调试构建在跨线程调用时终止；发布构建为空操作；分离状态下不做检查。
    void verifyAccess() const;

protected:
    /// @brief 构造附加到指定调度器的对象。
    /// @param[in] dispatcher 所属调度器，必须比对象存活更久。
    explicit DispatcherObject(Dispatcher& dispatcher);

    /// @brief 构造分离对象，供声明式构建器使用。
    DispatcherObject() noexcept = default;

private:
    Dispatcher* dispatcher_ = nullptr;
};

} // namespace jewel
