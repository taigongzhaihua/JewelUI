#include "win32_internal.hpp"

namespace jewel::platform::win32 {

float dpiScaleFromDpi(UINT dpi) noexcept {
    return dpi != 0 ? static_cast<float>(dpi) / kReferenceDpi : 1.0f;
}

float windowDpiScale(HWND window) noexcept {
    if (window != nullptr) {
        if (const UINT dpi = ::GetDpiForWindow(window); dpi != 0) {
            return dpiScaleFromDpi(dpi);
        }
    }
    return dpiScaleFromDpi(::GetDpiForSystem());
}

DisplayInfo displayInfoFor(HWND window) {
    DisplayInfo info;
    info.dpiScale = windowDpiScale(window);

    const HMONITOR monitor = ::MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    MONITORINFOEXW monitorInfo{};
    monitorInfo.cbSize = sizeof(monitorInfo);
    if (::GetMonitorInfoW(monitor, &monitorInfo) != FALSE) {
        const RECT& area = monitorInfo.rcWork;
        info.workArea = Rect{
            pixelsToDip(static_cast<float>(area.left), info.dpiScale),
            pixelsToDip(static_cast<float>(area.top), info.dpiScale),
            pixelsToDip(static_cast<float>(area.right - area.left), info.dpiScale),
            pixelsToDip(static_cast<float>(area.bottom - area.top), info.dpiScale),
        };
        info.name = toUtf8(monitorInfo.szDevice);
    }
    return info;
}

} // namespace jewel::platform::win32
