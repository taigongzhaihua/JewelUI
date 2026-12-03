#pragma once

/// @file
/// @brief 引用计数对象 `Object` 与弱引用内部支撑。

// MSVC reports 199711L for __cplusplus unless /Zc:__cplusplus is passed.
#if defined(_MSVC_LANG)
static_assert(_MSVC_LANG >= 202002L, "JewelUI requires C++20 or later");
#else
static_assert(__cplusplus >= 202002L, "JewelUI requires C++20 or later");
#endif

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include <jewel/core/export.hpp>

namespace jewel {

/// @brief 弱引用句柄。
/// @tparam T 被引用对象的类型。
template <class T>
class WeakRef;

/// @brief 引用计数与弱引用的内部支撑。
namespace detail {

/// @brief 不透明引用计数块。
///
/// 定义在 `src/core/object.cpp`，把计数的具体实现挡在公开头文件之外。
struct RefCountBlock;

/// @brief 通过弱句柄尝试增加一个强引用。
///
/// 对象已销毁时返回 `false` 且不修改计数；`WeakRef::lock()` 依赖该语义。
/// @param[in] block 弱引用计数块。
/// @return 成功增加强引用时为 `true`。
JEWEL_API bool tryAddStrongRef(const std::weak_ptr<RefCountBlock>& block) noexcept;

/// @brief 判断弱句柄是否已失效。
/// @param[in] block 弱引用计数块。
/// @return 对象已销毁时为 `true`。
JEWEL_API bool isExpired(const std::weak_ptr<RefCountBlock>& block) noexcept;

} // namespace detail

/// @brief 所有 JewelUI 对象的根。
///
/// 对象采用侵入式引用计数：构造产生一个引用，由 `Ref<T>` 接管；
/// 最后一个引用释放时对象销毁，销毁发生在释放引用的线程。
///
/// @par 生命周期
/// 派生对象必须由 `Ref<T>` 持有；栈上创建或直接 `delete` 都是错误用法。
/// @par 线程安全
/// `addRef()` 与 `release()` 可在任意线程调用；其余成员遵循派生类的线程约束。
class JEWEL_API Object {
public:
    /// @brief 禁止复制：对象身份不可复制。
    Object(const Object&) = delete;

    /// @brief 禁止复制赋值：对象身份不可复制。
    Object& operator=(const Object&) = delete;

    /// @brief 销毁对象；只应由最后一个 `Ref` 触发。
    virtual ~Object();

    /// @brief 增加一个强引用。
    /// @par 线程安全
    /// 可在任意线程调用。
    void addRef() const noexcept;

    /// @brief 释放一个强引用；计数归零时销毁对象。
    ///
    /// 调用后不得再访问对象，除非同时持有其他强引用。
    /// @par 线程安全
    /// 可在任意线程调用。
    void release() const noexcept;

    /// @brief 当前强引用计数，仅用于诊断。
    /// @return 强引用数量；不得据此决定所有权。
    std::uint32_t refCount() const noexcept;

    /// @brief 日志与诊断使用的对象名。
    /// @return 对象名；未设置时为空。
    std::string_view debugName() const noexcept;

    /// @brief 设置日志与诊断使用的对象名。
    ///
    /// 必须在对象被其他线程共享之前调用；之后的并发读取是安全的。
    /// @param[in] name 新对象名。
    void setDebugName(std::string name);

protected:
    /// @brief 构造未命名对象，初始引用计数为 1。
    Object() noexcept;

private:
    template <class T>
    friend class WeakRef;

    std::shared_ptr<detail::RefCountBlock> refBlock_;
    std::string debugName_;
};

} // namespace jewel
