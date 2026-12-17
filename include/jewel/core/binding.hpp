#pragma once

/// @file
/// @brief 控件属性与数据源之间的绑定 `Binding<T>`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <concepts>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>

#include <jewel/core/computed.hpp>
#include <jewel/core/object.hpp>
#include <jewel/core/property.hpp>
#include <jewel/core/ref.hpp>
#include <jewel/core/subscription.hpp>

namespace jewel {

/// @brief 绑定的数据流向。
enum class BindingMode {
    OneWay,         ///< 源到目标，目标只读。
    TwoWay,         ///< 双向同步。
    OneTime,        ///< 期望只推送初值；当前控件绑定仍订阅源变化。
    OneWayToSource  ///< 允许目标写回；当前控件绑定仍读取并订阅源。
};

/// @brief 绑定模式的可读名称。
/// @param[in] mode 目标模式。
/// @return 模式名称，例如 `"TwoWay"`；未知值返回 `"Unknown"`。
JEWEL_API std::string_view toString(BindingMode mode) noexcept;

/// @brief 绑定句柄的前向声明。
/// @tparam T 值类型。
template <class T>
class Binding;

/// @brief 绑定的数据源与派生实现的内部支撑。
namespace detail {

/// @brief 绑定内部构造入口。
struct BindingAccess;

/// @brief 只读值生产者，可选写回通道。
///
/// @tparam T 值类型。
/// @par 线程安全
/// 实现方负责同步自身状态；`snapshot()` 应可在任意线程调用。
template <class T>
class BindingSource {
public:
    /// @brief 构造数据源。
    BindingSource() = default;

    /// @brief 禁止复制：数据源身份与订阅绑定。
    BindingSource(const BindingSource&) = delete;

    /// @brief 禁止复制赋值：数据源身份与订阅绑定。
    BindingSource& operator=(const BindingSource&) = delete;

    /// @brief 销毁数据源并结束订阅。
    virtual ~BindingSource() = default;

    /// @brief 判断数据源是否仍然连接。
    /// @return 源对象存活时为 `true`。
    virtual bool connected() const noexcept = 0;

    /// @brief 判断数据源是否支持写回。
    /// @return 支持写回时为 `true`。
    virtual bool writable() const noexcept = 0;

    /// @brief 取得当前值。
    ///
    /// 连接时返回实时值；断开时返回最后观测值或调用方回退值。
    /// @param[in] fallback 调用方提供的回退值。
    /// @return 当前值或回退值。
    virtual T snapshot(const std::optional<T>& fallback) const = 0;

    /// @brief 订阅值变更。
    /// @param[in] handler 值处理函数。
    /// @return 订阅句柄。
    virtual Subscription subscribe(std::function<void(const T&)> handler) const = 0;

    /// @brief 写回一个值；不可写时为空操作。
    /// @param[in] value 待写入的值。
    virtual void write(const T& value) const { (void)value; }
};

/// @brief 记住最后一次实时值，使断开的绑定仍能显示。
///
/// @tparam T 值类型。
template <class T>
class BindingSourceBase : public BindingSource<T> {
public:
    /// @brief 取得当前值，并更新最后观测值。
    /// @param[in] fallback 断开时的回退值。
    /// @return 实时值、回退值或最后观测值。
    T snapshot(const std::optional<T>& fallback) const override {
        if (std::optional<T> live = readLive()) {
            const std::lock_guard<std::mutex> lock(mutex_);
            last_ = *live;
            return *live;
        }
        const std::lock_guard<std::mutex> lock(mutex_);
        if (fallback.has_value()) {
            return *fallback;
        }
        if (last_.has_value()) {
            return *last_;
        }
        return T{};
    }

protected:
    virtual std::optional<T> readLive() const = 0;

    mutable std::mutex mutex_;
    mutable std::optional<T> last_;
};

/// @brief 绑定到 `Property` 的数据源。
/// @tparam T 值类型。
template <class T>
class PropertyBindingSource final : public BindingSourceBase<T> {
public:
    /// @brief 以属性核心构造数据源。
    /// @param[in] core 属性核心的弱引用。
    explicit PropertyBindingSource(std::weak_ptr<PropertyCore<T>> core) : core_(std::move(core)) {}

    /// @brief 判断属性是否存活。
    /// @return 属性核心未过期时为 `true`。
    bool connected() const noexcept override { return !core_.expired(); }

    /// @brief 判断是否支持写回。
    /// @return 始终为 `true`。
    bool writable() const noexcept override { return true; }

    /// @brief 订阅属性变更。
    /// @param[in] handler 值处理函数。
    /// @return 订阅句柄；属性已销毁时为空。
    Subscription subscribe(std::function<void(const T&)> handler) const override {
        if (const std::shared_ptr<PropertyCore<T>> core = core_.lock()) {
            return core->subscribe(std::move(handler));
        }
        return {};
    }

    /// @brief 写回属性值。
    /// @param[in] value 新值。
    void write(const T& value) const override {
        if (const std::shared_ptr<PropertyCore<T>> core = core_.lock()) {
            core->set(value, false);
        }
    }

protected:
    std::optional<T> readLive() const override {
        if (const std::shared_ptr<PropertyCore<T>> core = core_.lock()) {
            return core->get();
        }
        return std::nullopt;
    }

private:
    std::weak_ptr<PropertyCore<T>> core_;
};

/// @brief 绑定到 `Computed` 的只读数据源。
/// @tparam T 值类型。
template <class T>
class ComputedBindingSource final : public BindingSourceBase<T> {
public:
    /// @brief 以计算值核心构造数据源。
    /// @param[in] core 计算值核心的弱引用。
    explicit ComputedBindingSource(std::weak_ptr<ComputedCore<T>> core) : core_(std::move(core)) {}

    /// @brief 判断计算值是否存活。
    /// @return 计算值核心未过期时为 `true`。
    bool connected() const noexcept override { return !core_.expired(); }

    /// @brief 判断是否支持写回。
    /// @return 始终为 `false`。
    bool writable() const noexcept override { return false; }

    /// @brief 订阅计算值变更。
    /// @param[in] handler 值处理函数。
    /// @return 订阅句柄；计算值已销毁时为空。
    Subscription subscribe(std::function<void(const T&)> handler) const override {
        if (const std::shared_ptr<ComputedCore<T>> core = core_.lock()) {
            return core->subscribe(std::move(handler));
        }
        return {};
    }

protected:
    std::optional<T> readLive() const override {
        if (const std::shared_ptr<ComputedCore<T>> core = core_.lock()) {
            return core->get();
        }
        return std::nullopt;
    }

private:
    std::weak_ptr<ComputedCore<T>> core_;
};

/// @brief 绑定到对象成员属性的数据源。
/// @tparam Owner 成员所属对象类型。
/// @tparam T 值类型。
template <class Owner, class T>
class MemberPropertyBindingSource final : public BindingSourceBase<T> {
public:
    /// @brief 以所有者弱引用与成员指针构造数据源。
    /// @param[in] owner 所有者弱引用。
    /// @param[in] member 属性成员指针。
    MemberPropertyBindingSource(WeakRef<Owner> owner, Property<T> Owner::* member)
        : owner_(std::move(owner)), member_(member) {}

    /// @brief 判断所有者是否存活。
    /// @return 所有者未过期时为 `true`。
    bool connected() const noexcept override { return !owner_.expired(); }

    /// @brief 判断是否支持写回。
    /// @return 始终为 `true`。
    bool writable() const noexcept override { return true; }

    /// @brief 订阅成员属性变更。
    /// @param[in] handler 值处理函数。
    /// @return 订阅句柄；所有者已销毁时为空。
    Subscription subscribe(std::function<void(const T&)> handler) const override {
        if (const Ref<Owner> owner = owner_.lock()) {
            return (owner.get()->*member_).subscribe(std::move(handler));
        }
        return {};
    }

    /// @brief 写回成员属性。
    /// @param[in] value 新值。
    void write(const T& value) const override {
        if (const Ref<Owner> owner = owner_.lock()) {
            (owner.get()->*member_).set(value);
        }
    }

protected:
    std::optional<T> readLive() const override {
        if (const Ref<Owner> owner = owner_.lock()) {
            return (owner.get()->*member_).get();
        }
        return std::nullopt;
    }

private:
    WeakRef<Owner> owner_;
    Property<T> Owner::* member_;
};

/// @brief 绑定到对象成员计算值的只读数据源。
/// @tparam Owner 成员所属对象类型。
/// @tparam T 值类型。
template <class Owner, class T>
class MemberComputedBindingSource final : public BindingSourceBase<T> {
public:
    /// @brief 以所有者弱引用与成员指针构造数据源。
    /// @param[in] owner 所有者弱引用。
    /// @param[in] member 计算值成员指针。
    MemberComputedBindingSource(WeakRef<Owner> owner, Computed<T> Owner::* member)
        : owner_(std::move(owner)), member_(member) {}

    /// @brief 判断所有者是否存活。
    /// @return 所有者未过期时为 `true`。
    bool connected() const noexcept override { return !owner_.expired(); }

    /// @brief 判断是否支持写回。
    /// @return 始终为 `false`。
    bool writable() const noexcept override { return false; }

    /// @brief 订阅成员计算值变更。
    /// @param[in] handler 值处理函数。
    /// @return 订阅句柄；所有者已销毁时为空。
    Subscription subscribe(std::function<void(const T&)> handler) const override {
        if (const Ref<Owner> owner = owner_.lock()) {
            return (owner.get()->*member_).subscribe(std::move(handler));
        }
        return {};
    }

protected:
    std::optional<T> readLive() const override {
        if (const Ref<Owner> owner = owner_.lock()) {
            return (owner.get()->*member_).get();
        }
        return std::nullopt;
    }

private:
    WeakRef<Owner> owner_;
    Computed<T> Owner::* member_;
};

/// @brief 恒定值的只读数据源。
/// @tparam T 值类型。
template <class T>
class ConstantBindingSource final : public BindingSourceBase<T> {
public:
    /// @brief 以常量构造数据源。
    /// @param[in] value 常量值。
    explicit ConstantBindingSource(T value) : value_(std::move(value)) {}

    /// @brief 判断数据源是否连接。
    /// @return 始终为 `true`。
    bool connected() const noexcept override { return true; }

    /// @brief 判断是否支持写回。
    /// @return 始终为 `false`。
    bool writable() const noexcept override { return false; }

    /// @brief 常量没有变更事件。
    /// @param[in] handler 未使用的处理函数。
    /// @return 空订阅。
    Subscription subscribe(std::function<void(const T&)>) const override { return {}; }

protected:
    std::optional<T> readLive() const override { return value_; }

private:
    T value_;
};

} // namespace detail

/// @brief 控件属性的值生产者，可选 TwoWay 写回通道。
///
/// @tparam T 值类型。
/// @par 线程安全
/// `value()` 与 `subscribe()` 可在任意线程调用；写回由数据源同步。
/// @par 生命周期
/// 句柄共享数据源；源对象销毁后绑定自动变为断开状态。
template <class T>
class Binding {
public:
    /// @brief 值类型。
    using value_type = T;

    /// @brief 构造空绑定。
    Binding() noexcept = default;

    /// @brief 复制绑定，共享数据源。
    Binding(const Binding&) = default;

    /// @brief 移动绑定。
    Binding(Binding&&) noexcept = default;

    /// @brief 复制赋值绑定。
    /// @return 自身引用。
    Binding& operator=(const Binding&) = default;

    /// @brief 移动赋值绑定。
    /// @return 自身引用。
    Binding& operator=(Binding&&) noexcept = default;

    /// @brief 销毁绑定句柄。
    ~Binding() = default;

    /// @brief 当前数据流向。
    /// @return 绑定模式。
    BindingMode mode() const noexcept { return mode_; }

    /// @brief 判断数据源是否仍然连接。
    /// @return 没有数据源或源对象已销毁时为 `false`。
    bool isConnected() const noexcept {
        return source_ != nullptr && source_->connected();
    }

    /// @brief 判断当前模式是否允许写回。
    /// @return `TwoWay` 或 `OneWayToSource` 且数据源支持写入时为 `true`。
    /// 这不保证源仍存活，连接状态另用 `isConnected()` 判断。
    bool canWrite() const noexcept {
        return source_ != nullptr && source_->writable() &&
               (mode_ == BindingMode::TwoWay || mode_ == BindingMode::OneWayToSource);
    }

    /// @brief 读取当前值。
    /// @return 优先返回实时值。普通属性断开后依次取显式回退值、最后读取的快照或 `T{}`。
    /// @par 线程安全
    /// 可在任意线程调用。
    T value() const requires std::default_initializable<T> {
        if (source_ != nullptr) {
            return source_->snapshot(fallback_);
        }
        if (fallback_.has_value()) {
            return *fallback_;
        }
        return T{};
    }

    /// @brief 通过 `TwoWay`/`OneWayToSource` 绑定写回。
    /// @param[in] value 待写入的值。
    void write(T value) const {
        if (canWrite()) {
            source_->write(value);
        }
    }

    /// @brief 订阅值变更。
    /// @param[in] handler 值处理函数。
    /// @return 订阅句柄；没有数据源时为空。
    [[nodiscard]] Subscription subscribe(std::function<void(const T&)> handler) const {
        if (source_ != nullptr) {
            return source_->subscribe(std::move(handler));
        }
        return {};
    }

    /// @brief 通过变换函数派生只读绑定。
    /// @tparam F 变换函数类型。
    /// @param[in] fn 把源值转换为目标值的函数。
    /// @return 新的只读绑定。
    template <class F>
    auto map(F&& fn) const -> Binding<std::invoke_result_t<F, const T&>>;

    /// @brief 设置源对象销毁后显示的回退值。
    /// @param[in] fallback 回退值。
    /// @return 带有回退值的绑定副本。
    Binding withFallback(T fallback) const {
        Binding copy = *this;
        copy.fallback_ = std::move(fallback);
        return copy;
    }

    /// @brief 设置数据流向。
    /// @param[in] mode 新的绑定模式。
    /// @return 使用新模式的绑定副本。
    Binding withMode(BindingMode mode) const {
        Binding copy = *this;
        copy.mode_ = mode;
        return copy;
    }

private:
    explicit Binding(std::shared_ptr<detail::BindingSource<T>> source, BindingMode mode) noexcept
        : source_(std::move(source)), mode_(mode) {}

    std::shared_ptr<detail::BindingSource<T>> source_;
    std::optional<T> fallback_;
    BindingMode mode_ = BindingMode::OneWay;

    friend struct detail::BindingAccess;
};

namespace detail {

/// @brief 把内部绑定经变换函数映射为另一种值类型。
/// @tparam T 源值类型。
/// @tparam U 目标值类型。
template <class T, class U>
class MapBindingSource final : public BindingSourceBase<U> {
public:
    /// @brief 以内部绑定与变换函数构造数据源。
    /// @param[in] inner 内部绑定。
    /// @param[in] map 值变换函数。
    MapBindingSource(Binding<T> inner, std::function<U(const T&)> map)
        : inner_(std::move(inner)), map_(std::move(map)) {}

    /// @brief 判断内部绑定是否连接。
    /// @return 内部绑定连接时为 `true`。
    bool connected() const noexcept override { return inner_.isConnected(); }

    /// @brief 判断是否支持写回。
    /// @return 始终为 `false`。
    bool writable() const noexcept override { return false; }

    /// @brief 订阅内部绑定并转发变换后的值。
    /// @param[in] handler 目标值处理函数。
    /// @return 订阅句柄。
    Subscription subscribe(std::function<void(const U&)> handler) const override {
        const std::function<U(const T&)> map = map_;
        return inner_.subscribe([handler = std::move(handler), map](const T& value) {
            handler(map(value));
        });
    }

protected:
    std::optional<U> readLive() const override {
        if (!inner_.isConnected()) {
            return std::nullopt;
        }
        return map_(inner_.value());
    }

private:
    Binding<T> inner_;
    std::function<U(const T&)> map_;
};

/// @brief 绑定内部构造入口。
struct BindingAccess {
    /// @brief 由数据源构造绑定。
    /// @tparam T 值类型。
    /// @param[in] source 数据源。
    /// @param[in] mode 绑定模式。
    /// @return 新的绑定句柄。
    template <class T>
    static Binding<T> make(std::shared_ptr<BindingSource<T>> source,
                           BindingMode mode = BindingMode::OneWay) noexcept {
        return Binding<T>(std::move(source), mode);
    }
};

} // namespace detail

template <class T>
template <class F>
auto Binding<T>::map(F&& fn) const -> Binding<std::invoke_result_t<F, const T&>> {
    using U = std::invoke_result_t<F, const T&>;
    if (source_ == nullptr) {
        Binding<U> empty;
        return empty.withMode(mode_);
    }
    return detail::BindingAccess::make<U>(
        std::make_shared<detail::MapBindingSource<T, U>>(*this, std::forward<F>(fn)), mode_);
}

/// @brief 绑定到调用方拥有的属性。
/// @tparam T 值类型。
/// @param[in] property 源属性；必须比绑定存活更久。
/// @return 单向绑定。
template <class T>
Binding<T> bind(Property<T>& property) {
    return detail::BindingAccess::make<T>(
        std::make_shared<detail::PropertyBindingSource<T>>(detail::PropertyAccess::core(property)));
}

/// @brief 绑定到调用方拥有的计算值。
/// @tparam T 值类型。
/// @param[in] computed 源计算值；必须比绑定存活更久。
/// @return 只读绑定。
template <class T>
Binding<T> bind(Computed<T>& computed) {
    return detail::BindingAccess::make<T>(
        std::make_shared<detail::ComputedBindingSource<T>>(detail::ComputedAccess::core(computed)));
}

/// @brief 绑定到引用计数对象的成员属性。
/// @tparam Owner 所有者类型。
/// @tparam T 值类型。
/// @param[in] owner 所有者强引用。
/// @param[in] member 属性成员指针。
/// @return 单向绑定；所有者销毁后断开。
template <class Owner, class T>
Binding<T> bind(Ref<Owner> owner, Property<T> Owner::* member) {
    return bind(WeakRef<Owner>(owner), member);
}

/// @brief 绑定到引用计数对象的成员属性。
/// @tparam Owner 所有者类型。
/// @tparam T 值类型。
/// @param[in] owner 所有者弱引用。
/// @param[in] member 属性成员指针。
/// @return 单向绑定；所有者销毁后断开。
template <class Owner, class T>
Binding<T> bind(WeakRef<Owner> owner, Property<T> Owner::* member) {
    return detail::BindingAccess::make<T>(
        std::make_shared<detail::MemberPropertyBindingSource<Owner, T>>(std::move(owner), member));
}

/// @brief 绑定到引用计数对象的成员计算值。
/// @tparam Owner 所有者类型。
/// @tparam T 值类型。
/// @param[in] owner 所有者强引用。
/// @param[in] member 计算值成员指针。
/// @return 只读绑定；所有者销毁后断开。
template <class Owner, class T>
Binding<T> bind(Ref<Owner> owner, Computed<T> Owner::* member) {
    return detail::BindingAccess::make<T>(
        std::make_shared<detail::MemberComputedBindingSource<Owner, T>>(WeakRef<Owner>(owner),
                                                                      member));
}

/// @brief 创建双向绑定：写回会推送到属性。
/// @tparam Owner 所有者类型。
/// @tparam T 值类型。
/// @param[in] owner 所有者强引用。
/// @param[in] member 属性成员指针。
/// @return 双向绑定。
template <class Owner, class T>
Binding<T> bindTwoWay(Ref<Owner> owner, Property<T> Owner::* member) {
    return detail::BindingAccess::make<T>(
        std::make_shared<detail::MemberPropertyBindingSource<Owner, T>>(WeakRef<Owner>(owner),
                                                                      member),
        BindingMode::TwoWay);
}

/// @brief 创建到属性的双向绑定。
/// @tparam T 值类型。
/// @param[in] property 源属性。
/// @return 双向绑定。
template <class T>
Binding<T> bindTwoWay(Property<T>& property) {
    return bind(property).withMode(BindingMode::TwoWay);
}

/// @brief 创建恒定值绑定，供始终需要 `Binding` 的 API 使用。
/// @tparam T 值类型。
/// @param[in] value 常量值。
/// @return 只读绑定。
template <class T>
Binding<T> constant(T value) {
    return detail::BindingAccess::make<T>(
        std::make_shared<detail::ConstantBindingSource<T>>(std::move(value)));
}

} // namespace jewel
