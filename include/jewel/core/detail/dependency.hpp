#pragma once

/// @file
/// @brief 计算值依赖追踪的内部接口。
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// MSVC 在未传入 /Zc:__cplusplus 时把 __cplusplus 报告为 199711L。
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <concepts>
#include <memory>
#include <utility>
#include <vector>

#include <jewel/core/detail/dependency.hpp>

namespace jewel::detail {

/// @brief 依赖方的前向声明。
class DependencySink;

/// @brief 可被 `Computed` 追踪读取的值源。
///
/// @par 线程安全
/// 实现方负责同步 `addDependent`/`removeDependent` 与自身状态的并发访问。
class DependencySource {
public:
    /// @brief 构造值源。
    DependencySource() = default;

    /// @brief 禁止复制：依赖关系与对象身份绑定。
    DependencySource(const DependencySource&) = delete;

    /// @brief 禁止复制赋值：依赖关系与对象身份绑定。
    DependencySource& operator=(const DependencySource&) = delete;

    /// @brief 销毁值源。
    virtual ~DependencySource() = default;

    /// @brief 登记一个依赖方。
    /// @param[in] sink 依赖方弱引用。
    virtual void addDependent(const std::weak_ptr<DependencySink>& sink) = 0;

    /// @brief 移除一个依赖方。
    /// @param[in] sink 依赖方弱引用。
    virtual void removeDependent(const std::weak_ptr<DependencySink>& sink) = 0;
};

/// @brief 被追踪的值源变化时接收通知；由 `Computed` 实现。
class DependencySink {
public:
    /// @brief 构造依赖方。
    DependencySink() = default;

    /// @brief 禁止复制：依赖关系与对象身份绑定。
    DependencySink(const DependencySink&) = delete;

    /// @brief 禁止复制赋值：依赖关系与对象身份绑定。
    DependencySink& operator=(const DependencySink&) = delete;

    /// @brief 销毁依赖方。
    virtual ~DependencySink() = default;

    /// @brief 依赖发生变化。
    ///
    /// 不得抛出异常；实现方应把异常转换为未处理异常报告。
    virtual void onDependencyChanged() noexcept = 0;
};

/// @brief 比较两个值是否相等。
///
/// `T` 提供 `operator==` 时按它比较；否则一律视为不相等，使每次写入都
/// 触发通知。
/// @tparam T 值类型。
/// @param[in] lhs 左值。
/// @param[in] rhs 右值。
/// @return 相等时为 `true`；没有相等比较时始终为 `false`。
template <class T>
constexpr bool valuesEqual(const T& lhs, const T& rhs) {
    if constexpr (requires {
                      { lhs == rhs } -> std::convertible_to<bool>;
                  }) {
        return static_cast<bool>(lhs == rhs);
    } else {
        return false;
    }
}

/// @brief 判断两个弱句柄是否指向同一对象。
/// @tparam T 左值类型。
/// @tparam U 右值类型。
/// @param[in] lhs 左句柄。
/// @param[in] rhs 右句柄。
/// @return 指向同一对象时为 `true`。
template <class T, class U>
bool sameOwner(const std::weak_ptr<T>& lhs, const std::weak_ptr<U>& rhs) noexcept {
    return !lhs.owner_before(rhs) && !rhs.owner_before(lhs);
}

/// @brief 记录一次 `Computed` 求值期间在当前线程读取过的值源。
///
/// @par 线程安全
/// 非线程安全；每个求值线程使用独立实例。
class DependencyTracker {
public:
    /// @brief 记录一个被读取的值源；重复登记会被忽略。
    /// @param[in] source 被读取的值源。
    void record(const std::weak_ptr<DependencySource>& source) {
        if (source.expired()) {
            return;
        }
        for (const std::weak_ptr<DependencySource>& existing : sources_) {
            if (sameOwner(existing, source)) {
                return;
            }
        }
        sources_.push_back(source);
    }

    /// @brief 取出已记录的值源并清空追踪器。
    /// @return 本次求值读取的值源列表。
    std::vector<std::weak_ptr<DependencySource>> take() noexcept { return std::move(sources_); }

private:
    std::vector<std::weak_ptr<DependencySource>> sources_;
};

/// @brief 当前线程的追踪器槽位。
/// @return 线程局部槽位的引用。
inline DependencyTracker*& trackerSlot() noexcept {
    thread_local DependencyTracker* slot = nullptr;
    return slot;
}

/// @brief 当前线程正在使用的追踪器。
/// @return 追踪器指针；未安装时返回 `nullptr`。
inline DependencyTracker* activeTracker() noexcept {
    return trackerSlot();
}

/// @brief 向当前线程的追踪器记录一次依赖读取。
/// @param[in] source 被读取的值源。
inline void recordDependency(const std::weak_ptr<DependencySource>& source) {
    if (DependencyTracker* tracker = activeTracker()) {
        tracker->record(source);
    }
}

/// @brief 在当前作用域安装追踪器，使读取自动登记依赖。
///
/// 析构时恢复此前安装的追踪器。
class ScopedDependencyTracker {
public:
    /// @brief 安装追踪器。
    /// @param[in] tracker 本作用域使用的追踪器；必须比作用域存活更久。
    explicit ScopedDependencyTracker(DependencyTracker& tracker) noexcept
        : previous_(trackerSlot()) {
        trackerSlot() = &tracker;
    }

    /// @brief 恢复此前安装的追踪器。
    ~ScopedDependencyTracker() { trackerSlot() = previous_; }

    /// @brief 禁止复制：作用域与线程槽位一一对应。
    ScopedDependencyTracker(const ScopedDependencyTracker&) = delete;

    /// @brief 禁止复制赋值：作用域与线程槽位一一对应。
    ScopedDependencyTracker& operator=(const ScopedDependencyTracker&) = delete;

private:
    DependencyTracker* previous_;
};

} // namespace jewel::detail
