#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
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

enum class BindingMode { OneWay, TwoWay, OneTime, OneWayToSource };

JEWEL_API std::string_view toString(BindingMode mode) noexcept;

template <class T>
class Binding;

namespace detail {

struct BindingAccess;

/// Read-only value producer with an optional write-back channel.
template <class T>
class BindingSource {
public:
    BindingSource() = default;
    BindingSource(const BindingSource&) = delete;
    BindingSource& operator=(const BindingSource&) = delete;
    virtual ~BindingSource() = default;

    virtual bool connected() const noexcept = 0;
    virtual bool writable() const noexcept = 0;

    /// Live value when connected; otherwise the last observed value or the
    /// caller's fallback.
    virtual T snapshot(const std::optional<T>& fallback) const = 0;

    virtual Subscription subscribe(std::function<void(const T&)> handler) const = 0;
    virtual void write(const T& value) const { (void)value; }
};

/// Remembers the last live value so a disconnected binding can keep showing it.
template <class T>
class BindingSourceBase : public BindingSource<T> {
public:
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

template <class T>
class PropertyBindingSource final : public BindingSourceBase<T> {
public:
    explicit PropertyBindingSource(std::weak_ptr<PropertyCore<T>> core) : core_(std::move(core)) {}

    bool connected() const noexcept override { return !core_.expired(); }
    bool writable() const noexcept override { return true; }

    Subscription subscribe(std::function<void(const T&)> handler) const override {
        if (const std::shared_ptr<PropertyCore<T>> core = core_.lock()) {
            return core->subscribe(std::move(handler));
        }
        return {};
    }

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

template <class T>
class ComputedBindingSource final : public BindingSourceBase<T> {
public:
    explicit ComputedBindingSource(std::weak_ptr<ComputedCore<T>> core) : core_(std::move(core)) {}

    bool connected() const noexcept override { return !core_.expired(); }
    bool writable() const noexcept override { return false; }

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

template <class Owner, class T>
class MemberPropertyBindingSource final : public BindingSourceBase<T> {
public:
    MemberPropertyBindingSource(WeakRef<Owner> owner, Property<T> Owner::* member)
        : owner_(std::move(owner)), member_(member) {}

    bool connected() const noexcept override { return !owner_.expired(); }
    bool writable() const noexcept override { return true; }

    Subscription subscribe(std::function<void(const T&)> handler) const override {
        if (const Ref<Owner> owner = owner_.lock()) {
            return (owner.get()->*member_).subscribe(std::move(handler));
        }
        return {};
    }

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

template <class Owner, class T>
class MemberComputedBindingSource final : public BindingSourceBase<T> {
public:
    MemberComputedBindingSource(WeakRef<Owner> owner, Computed<T> Owner::* member)
        : owner_(std::move(owner)), member_(member) {}

    bool connected() const noexcept override { return !owner_.expired(); }
    bool writable() const noexcept override { return false; }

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

template <class T>
class ConstantBindingSource final : public BindingSourceBase<T> {
public:
    explicit ConstantBindingSource(T value) : value_(std::move(value)) {}

    bool connected() const noexcept override { return true; }
    bool writable() const noexcept override { return false; }
    Subscription subscribe(std::function<void(const T&)>) const override { return {}; }

protected:
    std::optional<T> readLive() const override { return value_; }

private:
    T value_;
};

} // namespace detail

/// Producer of values for a control property, with an optional TwoWay write
/// path back to the source.
template <class T>
class Binding {
public:
    using value_type = T;

    Binding() noexcept = default;
    Binding(const Binding&) = default;
    Binding(Binding&&) noexcept = default;
    Binding& operator=(const Binding&) = default;
    Binding& operator=(Binding&&) noexcept = default;
    ~Binding() = default;

    BindingMode mode() const noexcept { return mode_; }

    /// False when there is no source or the source object has been destroyed.
    bool isConnected() const noexcept {
        return source_ != nullptr && source_->connected();
    }

    bool canWrite() const noexcept {
        return source_ != nullptr && source_->writable() &&
               (mode_ == BindingMode::TwoWay || mode_ == BindingMode::OneWayToSource);
    }

    /// Current snapshot; callable from any thread.
    T value() const requires std::default_initializable<T> {
        if (source_ != nullptr) {
            return source_->snapshot(fallback_);
        }
        if (fallback_.has_value()) {
            return *fallback_;
        }
        return T{};
    }

    /// Writes back through a TwoWay/OneWayToSource binding; no-op otherwise.
    void write(T value) const {
        if (canWrite()) {
            source_->write(value);
        }
    }

    [[nodiscard]] Subscription subscribe(std::function<void(const T&)> handler) const {
        if (source_ != nullptr) {
            return source_->subscribe(std::move(handler));
        }
        return {};
    }

    /// Derives a read-only binding by transforming every value.
    template <class F>
    auto map(F&& fn) const -> Binding<std::invoke_result_t<F, const T&>>;

    /// Value shown once the source is gone.
    Binding withFallback(T fallback) const {
        Binding copy = *this;
        copy.fallback_ = std::move(fallback);
        return copy;
    }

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

template <class T, class U>
class MapBindingSource final : public BindingSourceBase<U> {
public:
    MapBindingSource(Binding<T> inner, std::function<U(const T&)> map)
        : inner_(std::move(inner)), map_(std::move(map)) {}

    bool connected() const noexcept override { return inner_.isConnected(); }
    bool writable() const noexcept override { return false; }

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

struct BindingAccess {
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

/// Binds to a property owned by the caller.
template <class T>
Binding<T> bind(Property<T>& property) {
    return detail::BindingAccess::make<T>(
        std::make_shared<detail::PropertyBindingSource<T>>(detail::PropertyAccess::core(property)));
}

/// Binds to a computed value owned by the caller.
template <class T>
Binding<T> bind(Computed<T>& computed) {
    return detail::BindingAccess::make<T>(
        std::make_shared<detail::ComputedBindingSource<T>>(detail::ComputedAccess::core(computed)));
}

/// Binds to a property member of a reference-counted owner.
template <class Owner, class T>
Binding<T> bind(Ref<Owner> owner, Property<T> Owner::* member) {
    return bind(WeakRef<Owner>(owner), member);
}

template <class Owner, class T>
Binding<T> bind(WeakRef<Owner> owner, Property<T> Owner::* member) {
    return detail::BindingAccess::make<T>(
        std::make_shared<detail::MemberPropertyBindingSource<Owner, T>>(std::move(owner), member));
}

template <class Owner, class T>
Binding<T> bind(Ref<Owner> owner, Computed<T> Owner::* member) {
    return detail::BindingAccess::make<T>(
        std::make_shared<detail::MemberComputedBindingSource<Owner, T>>(WeakRef<Owner>(owner),
                                                                      member));
}

/// Two-way binding: writes are pushed back into the property.
template <class Owner, class T>
Binding<T> bindTwoWay(Ref<Owner> owner, Property<T> Owner::* member) {
    return detail::BindingAccess::make<T>(
        std::make_shared<detail::MemberPropertyBindingSource<Owner, T>>(WeakRef<Owner>(owner),
                                                                      member),
        BindingMode::TwoWay);
}

template <class T>
Binding<T> bindTwoWay(Property<T>& property) {
    return bind(property).withMode(BindingMode::TwoWay);
}

/// Constant binding, for APIs that always expect a Binding.
template <class T>
Binding<T> constant(T value) {
    return detail::BindingAccess::make<T>(
        std::make_shared<detail::ConstantBindingSource<T>>(std::move(value)));
}

} // namespace jewel
