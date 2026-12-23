#pragma once

/// @file
/// @brief 附加行为基类 `Behavior` 与行为类型标识。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <jewel/core/export.hpp>
#include <jewel/ui/input.hpp>
#include <jewel/ui/type_id.hpp>

#include <concepts>
#include <memory>
#include <tuple>
#include <type_traits>
#include <utility>

namespace jewel {

/// @brief 控件基类的前向声明。
class Control;

/// @brief 可复用的控件行为：输入处理、手势与状态机（设计 05 §7.5）。
///
/// 行为附加到控件并跟随其生命周期。它在控件自身处理器之前看到路由事件，
/// 按 `priority()` 排序，并决定控件是否仍应处理该事件
/// （`suppressDefault()`）。
///
/// 行为只拥有逻辑，从不绘制。视觉结构属于模板，两者因此可以独立替换。
///
/// @par 线程安全
/// 仅限控件所属线程；事件回调在 UI 线程同步执行。
/// @par 生命周期
/// 由 `BehaviorHandle` 或控件持有；控件销毁时自动分离。
class JEWEL_API Behavior {
public:
    /// @brief 销毁行为。
    virtual ~Behavior();

    /// @brief 禁止复制：行为实例与一次附加绑定。
    Behavior(const Behavior&) = delete;

    /// @brief 禁止复制赋值：行为实例与一次附加绑定。
    Behavior& operator=(const Behavior&) = delete;

    /// @brief 事件处理优先级。
    ///
    /// 数值越大越先执行；相同优先级保持附加顺序。每个事件都会读取，因此
    /// 行为可以在运行时调整优先级。
    /// @return 优先级。
    virtual int priority() const { return 0; }

    /// @brief 标记事件后是否阻止控件默认处理。
    /// @return 为 `true` 时控件自身的处理器被跳过；观察型行为通常返回
    /// `false`。
    virtual bool suppressDefault() const { return false; }

    /// @brief 行为附加到控件时调用。
    ///
    /// 可以在此附加其他行为；再次附加同类型行为会被拒绝。
    /// @param[in] control 所属控件。
    virtual void onAttached(Control& control) { (void)control; }

    /// @brief 行为分离或控件销毁时调用。
    /// @param[in] control 原所属控件。
    virtual void onDetached(Control& control) { (void)control; }

    /// @brief 处理指针事件。
    /// @param[in] control 所属控件。
    /// @param[in,out] args 事件参数；可标记为已处理。
    virtual void onPointerEvent(Control& control, PointerEventArgs& args) {
        (void)control;
        (void)args;
    }

    /// @brief 处理键盘事件。
    /// @param[in] control 所属控件。
    /// @param[in,out] args 事件参数；可标记为已处理。
    virtual void onKeyEvent(Control& control, KeyEventArgs& args) {
        (void)control;
        (void)args;
    }

    /// @brief 处理文本输入。
    /// @param[in] control 所属控件。
    /// @param[in,out] args 事件参数；可标记为已处理。
    virtual void onTextInput(Control& control, TextInputEventArgs& args) {
        (void)control;
        (void)args;
    }

    /// @brief 处理焦点变化。
    /// @param[in] control 所属控件。
    /// @param[in,out] args 事件参数。
    virtual void onFocusChanged(Control& control, FocusEventArgs& args) {
        (void)control;
        (void)args;
    }

protected:
    /// @brief 构造行为。
    Behavior() = default;
};

/// @brief 行为类型的身份，用于冲突检测。
///
/// 同一行为类型最多附加到控件一次：两个相同手势处理器会争抢同一批事件，
/// 且无法确定顺序。
/// @tparam B 行为类型。
/// @return 该类型的稳定标识。
template <class B>
TypeId behaviorTypeOf() noexcept {
    static_assert(std::is_base_of_v<Behavior, B>, "behaviorTypeOf<T> requires a Behavior type");
    static const char tag = 0;
    return TypeId(&tag);
}

/// @brief 声明式行为的不可变构造配置。
namespace detail {

/// @brief 只共享构造参数，不跨控件共享运行中的行为。
struct BehaviorDeclaration {
    TypeId type; ///< 行为类型。
    /// @brief 销毁声明。
    virtual ~BehaviorDeclaration() = default;
    /// @brief 为一次附加创建新实例。
    /// @return 独立的行为实例。
    virtual std::shared_ptr<Behavior> create() const = 0;
    /// @brief 比较同一行为的构造配置。
    /// @param[in] other 新声明。
    /// @return 可保留原实例时为真。
    virtual bool matches(const BehaviorDeclaration& other) const = 0;
};

/// @brief 按值保存可重复使用的行为参数。
/// @tparam B 行为类型。
/// @tparam Args 参数的存储类型。
template <class B, class... Args>
class BehaviorConfig final : public BehaviorDeclaration {
public:
    /// @brief 保存构造参数。
    /// @param[in] args 行为参数。
    explicit BehaviorConfig(Args... args) : args_(std::move(args)...) {
        type = behaviorTypeOf<B>();
    }

    /// @brief 用保存的参数构造行为。
    /// @return 新实例。
    std::shared_ptr<Behavior> create() const override {
        return std::apply([](const auto&... args) { return std::make_shared<B>(args...); }, args_);
    }

    /// @brief 不可比较的参数只在复用同一声明时匹配。
    /// @param[in] other 待比较的声明。
    /// @return 是否可复用。
    bool matches(const BehaviorDeclaration& other) const override {
        if (this == &other) {
            return true;
        }
        if constexpr ((std::equality_comparable<Args> && ...)) {
            const auto* config = dynamic_cast<const BehaviorConfig*>(&other);
            return config && args_ == config->args_;
        } else {
            return false;
        }
    }

private:
    std::tuple<Args...> args_;
};

/// @brief 可重复应用于不同控件的行为修饰项。
struct BehaviorAssignment {
    std::shared_ptr<const BehaviorDeclaration> config; ///< 共享配置，不共享实例。
};

} // namespace detail

/// @brief 为控件管道保存行为配置，挂载时再创建实例。
///
/// 参数按值保存；指针和视图不延长所指对象的生命周期。
/// @tparam B 行为类型。
/// @tparam Args 构造参数类型。
/// @param[in] args 每次创建实例时复用的参数。
/// @return 可保存、复制并用于多个控件的行为声明。
template <std::derived_from<Behavior> B, class... Args>
auto behavior(Args&&... args)
    requires (std::constructible_from<B, const std::decay_t<Args>&...> &&
              (std::constructible_from<std::decay_t<Args>, Args&&> && ...)) {
    using Config = detail::BehaviorConfig<B, std::decay_t<Args>...>;
    return detail::BehaviorAssignment{std::make_shared<const Config>(std::forward<Args>(args)...)};
}

} // namespace jewel
