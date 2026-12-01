#pragma once

// Minimal COM plumbing for the Win32 back end. WIC and DirectWrite both need a
// COM apartment and both hand back reference counted objects, so the wrappers
// live here instead of being duplicated per translation unit.

#include <combaseapi.h>
#include <cstdio>
#include <platform/win32/win32_internal.hpp>
#include <string>

namespace jewel::platform::win32 {

template <class T>
class ComPtr {
public:
    ComPtr() noexcept = default;

    ~ComPtr() { reset(); }

    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;

    ComPtr(ComPtr&& other) noexcept : pointer_(other.pointer_) { other.pointer_ = nullptr; }

    ComPtr& operator=(ComPtr&& other) noexcept {
        if (this != &other) {
            reset();
            pointer_ = other.pointer_;
            other.pointer_ = nullptr;
        }
        return *this;
    }

    T* get() const noexcept { return pointer_; }

    T* operator->() const noexcept { return pointer_; }

    T& operator*() const noexcept { return *pointer_; }

    T** address() noexcept { return &pointer_; }

    explicit operator bool() const noexcept { return pointer_ != nullptr; }

    /// Takes ownership of an already reference counted pointer.
    void attach(T* pointer) noexcept {
        reset();
        pointer_ = pointer;
    }

    void reset() noexcept {
        if (pointer_ != nullptr) {
            pointer_->Release();
            pointer_ = nullptr;
        }
    }

private:
    T* pointer_ = nullptr;
};

/// COM apartment guard. A thread that already uses another apartment model (the
/// UI thread is STA) is accepted instead of failing.
class ComScope {
public:
    ComScope() noexcept {
        result_ = ::CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        owns_ = SUCCEEDED(result_);
    }

    ~ComScope() {
        if (owns_) {
            ::CoUninitialize();
        }
    }

    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;

    bool usable() const noexcept { return owns_ || result_ == RPC_E_CHANGED_MODE; }

    HRESULT error() const noexcept { return result_; }

private:
    HRESULT result_ = E_FAIL;
    bool owns_ = false;
};

inline std::string hex(HRESULT result) {
    char buffer[16] = {};
    std::snprintf(buffer, sizeof(buffer), "0x%08lX", static_cast<unsigned long>(result));
    return buffer;
}

} // namespace jewel::platform::win32
