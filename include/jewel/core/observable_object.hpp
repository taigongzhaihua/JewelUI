#pragma once

/// @file
/// @brief 带属性变更聚合事件的视图模型基类 `ObservableObject`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include <jewel/core/object.hpp>
#include <jewel/core/subscription.hpp>

namespace jewel {

/// @brief 视图模型的便利基类：对象生命周期加属性变更事件流。
///
/// 属性成员各自发出变更通知；需要聚合事件时调用
/// `notifyPropertyChanged()`，诊断与绑定可统一订阅。
///
/// @par 线程安全
/// 仅限创建它的调度器线程访问。
/// @par 生命周期
/// 由 `Ref<T>` 持有；订阅者必须在对象销毁前释放订阅。
class JEWEL_API ObservableObject : public Object {
public:
    /// @brief 构造可观察对象。
    ObservableObject();

    /// @brief 销毁对象并结束全部订阅。
    ~ObservableObject() override;

    /// @brief 禁止复制：对象身份与订阅不可复制。
    ObservableObject(const ObservableObject&) = delete;

    /// @brief 禁止复制赋值：对象身份与订阅不可复制。
    ObservableObject& operator=(const ObservableObject&) = delete;

    /// @brief 订阅聚合属性变更事件。
    ///
    /// 处理函数在每次 `notifyPropertyChanged()` 时收到属性名；对象销毁后
    /// 订阅自动失效。
    /// @param[in] handler 属性变更处理函数。
    /// @return 订阅句柄，销毁即取消订阅。
    [[nodiscard]] Subscription subscribePropertyChanged(
        std::function<void(std::string_view propertyName)> handler);

protected:
    /// @brief 向聚合订阅者发布一次属性变更。
    /// @param[in] propertyName 发生变更的属性名。
    void notifyPropertyChanged(std::string_view propertyName);

private:
    struct Core;
    std::shared_ptr<Core> core_;
};

} // namespace jewel
