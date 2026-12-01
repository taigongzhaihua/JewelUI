#pragma once

namespace jewel::platform {

/// Opaque OS handle (HWND, HINSTANCE, VkSurfaceKHR, ...). Only platform and
/// render internals know what it points at.
struct NativeHandle {
    void* value = nullptr;

    explicit operator bool() const noexcept { return value != nullptr; }

    friend bool operator==(const NativeHandle&, const NativeHandle&) = default;
};

} // namespace jewel::platform
