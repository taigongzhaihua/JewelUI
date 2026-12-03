#pragma once

/// @file
/// @brief Win32 后端的最小 COM 支撑：引用计数指针与 COM 隔间守卫
///
/// @warning 内部接口：仅限 JewelUI 内部使用，不属于公开 ABI。

// WIC 与 DirectWrite 都需要 COM 隔间，并且都返回引用计数对象，因此把包装放在
// 这里，避免在每个翻译单元各写一遍。

#include <combaseapi.h>
#include <cstdio>
#include <platform/win32/win32_internal.hpp>
#include <string>

/// @brief Win32 后端的 COM 支撑与诊断工具
namespace jewel::platform::win32 {

/// @brief COM 接口的独占引用计数指针
///
/// 独占所有权：析构与 `reset()` 各释放一次引用。不可复制，只能通过移动转移。
/// @tparam T COM 接口类型，必须提供 `AddRef()` 与 `Release()`。
template <class T>
class ComPtr {
public:
    /// @brief 构造空指针
    ComPtr() noexcept = default;

    /// @brief 释放持有的引用
    ~ComPtr() { reset(); }

    /// @brief 禁止复制：引用计数所有权唯一
    ComPtr(const ComPtr&) = delete;

    /// @brief 禁止复制赋值：引用计数所有权唯一
    ComPtr& operator=(const ComPtr&) = delete;

    /// @brief 通过移动接管 `other` 的引用
    /// @param[in,out] other 源指针，移动后置空。
    ComPtr(ComPtr&& other) noexcept : pointer_(other.pointer_) { other.pointer_ = nullptr; }

    /// @brief 通过移动赋值接管 `other` 的引用，先释放自身持有的引用
    /// @param[in,out] other 源指针，移动后置空。
    ComPtr& operator=(ComPtr&& other) noexcept {
        if (this != &other) {
            reset();
            pointer_ = other.pointer_;
            other.pointer_ = nullptr;
        }
        return *this;
    }

    /// @brief 获取裸指针
    /// @return 持有的接口指针；空指针时为 `nullptr`。
    T* get() const noexcept { return pointer_; }

    /// @brief 成员访问运算符
    /// @return 持有的接口指针；为空时解引用未定义。
    T* operator->() const noexcept { return pointer_; }

    /// @brief 解引用运算符
    /// @return 接口引用；为空时未定义。
    T& operator*() const noexcept { return *pointer_; }

    /// @brief 取指针自身的地址，供接收 `T**` 的 COM 工厂函数使用
    ///
    /// 工厂函数会直接覆写该地址，已有引用必须调用方先 `reset()`，否则泄漏。
    /// @return 内部指针的地址。
    T** address() noexcept { return &pointer_; }

    /// @brief 判断是否持有接口
    /// @return 非空时为 `true`。
    explicit operator bool() const noexcept { return pointer_ != nullptr; }

    /// @brief 接管一个已经加过引用的指针
    /// @param[in] pointer 已计入引用的指针，所有权转移给本对象。
    void attach(T* pointer) noexcept {
        reset();
        pointer_ = pointer;
    }

    /// @brief 释放持有的引用并把指针置空
    void reset() noexcept {
        if (pointer_ != nullptr) {
            pointer_->Release();
            pointer_ = nullptr;
        }
    }

private:
    T* pointer_ = nullptr;
};

/// @brief COM 隔间守卫
///
/// 构造时按 MTA 初始化 COM，析构时只在本对象真正初始化成功时反初始化。线程已
/// 使用其他隔间模型（UI 线程为 STA）时接受现状而不是失败。
class ComScope {
public:
    /// @brief 在当前线程初始化 COM，必要时复用已有隔间
    ComScope() noexcept {
        result_ = ::CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        owns_ = SUCCEEDED(result_);
    }

    /// @brief 仅当本对象完成初始化时反初始化 COM
    ~ComScope() {
        if (owns_) {
            ::CoUninitialize();
        }
    }

    /// @brief 禁止复制：隔间与线程一一对应
    ComScope(const ComScope&) = delete;

    /// @brief 禁止复制赋值：隔间与线程一一对应
    ComScope& operator=(const ComScope&) = delete;

    /// @brief 判断当前线程是否可以调用 COM
    /// @return 本次调用初始化成功，或线程已处于其他隔间模型时为 `true`。
    bool usable() const noexcept { return owns_ || result_ == RPC_E_CHANGED_MODE; }

    /// @brief 本次初始化返回的 `HRESULT`
    /// @return 初始化结果；成功时为 `S_OK`。
    HRESULT error() const noexcept { return result_; }

private:
    HRESULT result_ = E_FAIL;
    bool owns_ = false;
};

/// @brief 把 `HRESULT` 格式化为 `0x` 开头的十六进制文本
/// @param[in] result 待格式化的结果码。
/// @return 定长十六进制文本，用于日志。
inline std::string hex(HRESULT result) {
    char buffer[16] = {};
    std::snprintf(buffer, sizeof(buffer), "0x%08lX", static_cast<unsigned long>(result));
    return buffer;
}

} // namespace jewel::platform::win32
