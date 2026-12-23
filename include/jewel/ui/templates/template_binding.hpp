#pragma once

/// @file
/// @brief 模板绑定 `TemplateBinding`：控件属性驱动部件属性。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/core/subscription.hpp>
#include <jewel/ui/property_descriptor.hpp>
#include <jewel/ui/widget.hpp>

#include <string>
#include <string_view>
#include <utility>

namespace jewel {

/// @brief 一条模板绑定：被模板化控件的属性驱动具名部件的属性（设计 05 §7.5）。
///
/// 它描述连接而不是持有连接：`ControlTemplate` 会被复制到每个使用它的控件，
/// 因此订阅属于控件实例。连接通过 `Widget::observeProperty` 建立，与声明式
/// 绑定走同一条观察者路径，所以模板绑定只写入目标属性，从不重建模板树。
///
/// @par 线程安全
/// 仅限 UI 线程。
/// @par 生命周期
/// 绑定描述由模板持有；返回的订阅由实例化模板的控件持有。
class JEWEL_API TemplateBindingBase {
public:
    /// @brief 销毁绑定描述。
    virtual ~TemplateBindingBase();

    /// @brief 禁止复制：绑定描述由模板共享持有。
    TemplateBindingBase(const TemplateBindingBase&) = delete;

    /// @brief 禁止复制赋值：绑定描述由模板共享持有。
    TemplateBindingBase& operator=(const TemplateBindingBase&) = delete;

    /// @brief 两端的值类型。
    /// @return 值类型标识；模板绑定不支持类型转换。
    virtual TypeId valueType() const noexcept = 0;

    /// @brief 目标部件名。
    /// @return 部件名视图。
    virtual std::string_view targetPart() const noexcept = 0;

    /// @brief 推送当前值并保持目标更新。
    /// @param[in] source 被模板化的控件。
    /// @param[in] target 目标部件控件。
    /// @return 订阅句柄，由实例化模板的控件持有。
    virtual Subscription connect(Widget& source, Widget& target) const = 0;

protected:
    /// @brief 构造绑定描述。
    TemplateBindingBase() = default;
};

/// @brief 类型化模板绑定：控件上的 `source` → 部件上的 `target`。
/// @tparam T 属性值类型。
template <class T>
class TemplateBinding final : public TemplateBindingBase {
public:
    /// @brief 构造绑定描述。
    /// @param[in] source 控件属性键。
    /// @param[in] targetPart 目标部件名。
    /// @param[in] target 部件属性键。
    TemplateBinding(const PropertyDescriptor<T>& source,
                    std::string targetPart,
                    const PropertyDescriptor<T>& target)
        : source_(&source), targetPart_(std::move(targetPart)), target_(&target) {}

    /// @brief 两端的值类型。
    /// @return `T` 的类型标识。
    TypeId valueType() const noexcept override { return TypeId(&detail::kPropertyValueTag<T>); }

    /// @brief 目标部件名。
    /// @return 部件名视图。
    std::string_view targetPart() const noexcept override { return targetPart_; }

    /// @brief 推送当前值并订阅后续变更。
    /// @param[in] source 被模板化的控件。
    /// @param[in] target 目标部件控件。
    /// @return 订阅句柄。
    Subscription connect(Widget& source, Widget& target) const override {
        static_cast<void>(target.setProperty(*target_, source.getProperty(*source_)));
        // 模板被替换或控件销毁时目标会离开控件树，因此处理器持有弱句柄
        // 而不是裸指针。
        WeakRef<Widget> weakTarget = target.weakSelf();
        const PropertyDescriptor<T>* key = target_;
        return source.observeProperty(*source_, [weakTarget, key](const T& value) {
            if (const Ref<Widget> alive = weakTarget.lock()) {
                alive->setProperty(*key, value);
            }
        });
    }

private:
    const PropertyDescriptor<T>* source_;
    std::string targetPart_;
    const PropertyDescriptor<T>* target_;
};

} // namespace jewel
