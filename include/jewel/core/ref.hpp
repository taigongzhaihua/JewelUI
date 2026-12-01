#pragma once

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <concepts>
#include <cstddef>
#include <memory>
#include <type_traits>
#include <utility>

#include <jewel/core/log.hpp>
#include <jewel/core/object.hpp>

namespace jewel {

template <class T>
class WeakRef;

/// Owning, copyable handle to an Object.
template <class T>
class Ref {
public:
    using element_type = T;

    constexpr Ref() noexcept = default;
    constexpr Ref(std::nullptr_t) noexcept {}

    /// Adopts an existing reference. Construction gives an object exactly one
    /// reference, so Ref<T>(new T) is the intended use; wrapping a raw pointer
    /// obtained from get() without addRef() is a double release.
    explicit Ref(T* ptr) noexcept : ptr_(ptr) {}

    template <class U>
        requires std::convertible_to<U*, T*>
    Ref(const Ref<U>& other) noexcept : ptr_(other.get()) {
        if (ptr_ != nullptr) {
            ptr_->addRef();
        }
    }

    Ref(const Ref& other) noexcept : ptr_(other.ptr_) {
        if (ptr_ != nullptr) {
            ptr_->addRef();
        }
    }

    Ref(Ref&& other) noexcept : ptr_(std::exchange(other.ptr_, nullptr)) {}

    Ref& operator=(const Ref& other) noexcept {
        if (this != &other) {
            Ref(other).swap(*this);
        }
        return *this;
    }

    Ref& operator=(Ref&& other) noexcept {
        if (this != &other) {
            Ref(std::move(other)).swap(*this);
        }
        return *this;
    }

    ~Ref() { reset(); }

    T* get() const noexcept { return ptr_; }

    T* operator->() const noexcept {
        JEWEL_ASSERT(ptr_ != nullptr);
        return ptr_;
    }

    T& operator*() const noexcept {
        JEWEL_ASSERT(ptr_ != nullptr);
        return *ptr_;
    }

    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    void reset() noexcept {
        static_assert(std::is_base_of_v<Object, T>, "Ref<T> requires T to derive from jewel::Object");
        if (T* ptr = std::exchange(ptr_, nullptr); ptr != nullptr) {
            ptr->release();
        }
    }

    void swap(Ref& other) noexcept { std::swap(ptr_, other.ptr_); }

    bool operator==(const Ref& other) const noexcept = default;

private:
    struct Adopt {};

    Ref(T* ptr, Adopt) noexcept : ptr_(ptr) {}

    static Ref adopt(T* ptr) noexcept { return Ref(ptr, Adopt{}); }

    template <class>
    friend class WeakRef;

    T* ptr_ = nullptr;
};

/// Non-owning handle. lock() yields a Ref when the object is still alive, and
/// stays correct when the last strong reference is released concurrently.
template <class T>
class WeakRef {
public:
    constexpr WeakRef() noexcept = default;

    WeakRef(const Ref<T>& ref) noexcept { assign(ref.get()); }

    template <class U>
        requires std::convertible_to<U*, T*>
    WeakRef(const Ref<U>& ref) noexcept {
        assign(ref.get());
    }

    WeakRef(const WeakRef&) noexcept = default;
    WeakRef(WeakRef&&) noexcept = default;
    WeakRef& operator=(const WeakRef&) noexcept = default;
    WeakRef& operator=(WeakRef&&) noexcept = default;
    ~WeakRef() = default;

    /// Returns a strong reference to the object, or an empty Ref once the
    /// object has been destroyed.
    Ref<T> lock() const noexcept {
        static_assert(std::is_base_of_v<Object, T>,
                      "WeakRef<T> requires T to derive from jewel::Object");
        if (!detail::tryAddStrongRef(block_)) {
            return {};
        }
        return Ref<T>::adopt(ptr_);
    }

    bool expired() const noexcept { return detail::isExpired(block_); }

    void reset() noexcept {
        block_.reset();
        ptr_ = nullptr;
    }

private:
    void assign(T* ptr) noexcept {
        ptr_ = ptr;
        block_ = ptr != nullptr ? ptr->refBlock_ : std::weak_ptr<detail::RefCountBlock>{};
    }

    std::weak_ptr<detail::RefCountBlock> block_;
    T* ptr_ = nullptr;
};

} // namespace jewel
