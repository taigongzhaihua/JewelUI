#pragma once

/// @file
/// @brief 强引用 `Ref<T>` 与弱引用 `WeakRef<T>`。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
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

/// @brief 弱引用句柄的前向声明。
/// @tparam T 被引用类型。
template <class T>
class WeakRef;

/// @brief 拥有对象并负责引用计数的可复制句柄。
///
/// 复制增加引用，移动转移引用，销毁或 `reset()` 释放引用。
///
/// @tparam T 被持有类型，必须派生自 `Object`。
/// @par 生命周期
/// 最后一个 `Ref` 释放时对象销毁。
/// @par 线程安全
/// 句柄本身不提供同步；引用计数操作是线程安全的。
template <class T>
class Ref {
public:
    /// @brief 被持有对象的类型。
    using element_type = T;

    /// @brief 构造空句柄。
    constexpr Ref() noexcept = default;

    /// @brief 构造空句柄。
    /// @param[in] nullptr_t 未使用的空指针标记。
    constexpr Ref(std::nullptr_t) noexcept {}

    /// @brief 接管一个已有的引用。
    ///
    /// 构造产生对象的唯一引用，因此预期用法是 `Ref<T>(new T)`；
    /// 用 `get()` 得到的裸指针再次包装而没有 `addRef()` 会导致重复释放。
    /// @param[in] ptr 新创建对象的指针，所有权转移给句柄。
    explicit Ref(T* ptr) noexcept : ptr_(ptr) {}

    /// @brief 从兼容类型的强引用构造。
    /// @tparam U 源类型，必须可转换为 `T*`。
    /// @param[in] other 源句柄；构造后引用计数加一。
    template <class U>
        requires std::convertible_to<U*, T*>
    Ref(const Ref<U>& other) noexcept : ptr_(other.get()) {
        if (ptr_ != nullptr) {
            ptr_->addRef();
        }
    }

    /// @brief 复制构造，引用计数加一。
    /// @param[in] other 源句柄。
    Ref(const Ref& other) noexcept : ptr_(other.ptr_) {
        if (ptr_ != nullptr) {
            ptr_->addRef();
        }
    }

    /// @brief 移动构造，引用所有权转移。
    /// @param[in,out] other 源句柄；构造后为空。
    Ref(Ref&& other) noexcept : ptr_(std::exchange(other.ptr_, nullptr)) {}

    /// @brief 复制赋值，先增加源引用再释放旧引用。
    /// @param[in] other 源句柄。
    /// @return 自身引用。
    Ref& operator=(const Ref& other) noexcept {
        if (this != &other) {
            Ref(other).swap(*this);
        }
        return *this;
    }

    /// @brief 移动赋值，引用所有权转移。
    /// @param[in,out] other 源句柄；赋值后为空。
    /// @return 自身引用。
    Ref& operator=(Ref&& other) noexcept {
        if (this != &other) {
            Ref(std::move(other)).swap(*this);
        }
        return *this;
    }

    /// @brief 释放持有的引用。
    ~Ref() { reset(); }

    /// @brief 读取裸指针。
    /// @return 被持有对象；空句柄返回 `nullptr`。
    T* get() const noexcept { return ptr_; }

    /// @brief 访问对象成员。
    /// @return 被持有对象的指针。
    /// @pre 句柄非空；调试构建会断言。
    T* operator->() const noexcept {
        JEWEL_ASSERT(ptr_ != nullptr);
        return ptr_;
    }

    /// @brief 解引用被持有对象。
    /// @return 被持有对象的引用。
    /// @pre 句柄非空；调试构建会断言。
    T& operator*() const noexcept {
        JEWEL_ASSERT(ptr_ != nullptr);
        return *ptr_;
    }

    /// @brief 判断句柄是否非空。
    /// @return 持有对象时为 `true`。
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    /// @brief 释放当前引用并置空。
    void reset() noexcept {
        static_assert(std::is_base_of_v<Object, T>, "Ref<T> requires T to derive from jewel::Object");
        if (T* ptr = std::exchange(ptr_, nullptr); ptr != nullptr) {
            ptr->release();
        }
    }

    /// @brief 交换两个句柄持有的对象。
    /// @param[in,out] other 交换对象。
    void swap(Ref& other) noexcept { std::swap(ptr_, other.ptr_); }

    /// @brief 按对象地址比较两个句柄。
    /// @param[in] other 待比较句柄。
    /// @return 指向同一对象时为 `true`。
    bool operator==(const Ref& other) const noexcept = default;

private:
    struct Adopt {};

    Ref(T* ptr, Adopt) noexcept : ptr_(ptr) {}

    static Ref adopt(T* ptr) noexcept { return Ref(ptr, Adopt{}); }

    template <class>
    friend class WeakRef;

    T* ptr_ = nullptr;
};

/// @brief 不拥有对象的弱引用句柄。
///
/// `lock()` 在对象仍存活时返回强引用；与最后一个强引用并发释放时仍然
/// 保持正确。
///
/// @tparam T 被引用类型，必须派生自 `Object`。
/// @par 线程安全
/// 可在任意线程调用 `lock()`、`expired()` 与 `reset()`。
template <class T>
class WeakRef {
public:
    /// @brief 构造空弱引用。
    constexpr WeakRef() noexcept = default;

    /// @brief 从强引用构造弱引用。
    /// @param[in] ref 源强引用；不增加其引用计数。
    WeakRef(const Ref<T>& ref) noexcept { assign(ref.get()); }

    /// @brief 从兼容类型的强引用构造弱引用。
    /// @tparam U 源类型，必须可转换为 `T*`。
    /// @param[in] ref 源强引用。
    template <class U>
        requires std::convertible_to<U*, T*>
    WeakRef(const Ref<U>& ref) noexcept {
        assign(ref.get());
    }

    /// @brief 复制构造弱引用。
    WeakRef(const WeakRef&) noexcept = default;

    /// @brief 移动构造弱引用。
    WeakRef(WeakRef&&) noexcept = default;

    /// @brief 复制赋值弱引用。
    /// @return 自身引用。
    WeakRef& operator=(const WeakRef&) noexcept = default;

    /// @brief 移动赋值弱引用。
    /// @return 自身引用。
    WeakRef& operator=(WeakRef&&) noexcept = default;

    /// @brief 销毁弱引用；不影响对象生命周期。
    ~WeakRef() = default;

    /// @brief 尝试取得对象的强引用。
    /// @return 对象存活时的新强引用；已销毁时为空。
    Ref<T> lock() const noexcept {
        static_assert(std::is_base_of_v<Object, T>,
                      "WeakRef<T> requires T to derive from jewel::Object");
        if (!detail::tryAddStrongRef(block_)) {
            return {};
        }
        return Ref<T>::adopt(ptr_);
    }

    /// @brief 判断对象是否已销毁。
    /// @return 对象已销毁时为 `true`。
    bool expired() const noexcept { return detail::isExpired(block_); }

    /// @brief 清除引用，之后 `lock()` 返回空。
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
