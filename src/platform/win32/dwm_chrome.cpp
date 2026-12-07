// Win11 窗口外观：圆角、系统背景材质、边框颜色与深色标题栏。
//
// 这些属性全部走 DWM，并且只在较新的系统上存在：Win10 上对应的 DWMWA_* 值会返回
// 失败，因此每一项都先按系统版本判断能力，再调用并容忍失败——外观不是功能，缺了
// 也不能让窗口创建失败。

#include "win32_internal.hpp"

#include <jewel/core/log.hpp>

#include <string>

#if !defined(NOMINMAX)
#define NOMINMAX
#endif
#include <windows.h>
// dwmapi.h 之后才有 DWMWA_* 常量；Win11 的几项 SDK 里可能没有，这里按数值兜底。
#include <dwmapi.h>

namespace jewel::platform::win32 {

namespace {

// Win11（22000）起支持圆角与边框颜色；22H2（22621）起支持系统背景材质。
constexpr DWORD kWin11Build = 22000;
constexpr DWORD kWin11BackdropBuild = 22621;
// Win10 1809（17763）起支持深色标题栏，但 1809/1903 用的是 19 号属性。
constexpr DWORD kDarkTitleBarBuild = 17763;
constexpr DWORD kDarkTitleBarModernBuild = 18985;

constexpr DWORD kDwmUseImmersiveDarkMode = 20;
constexpr DWORD kDwmUseImmersiveDarkModeLegacy = 19;
constexpr DWORD kDwmWindowCornerPreference = 33;
constexpr DWORD kDwmBorderColor = 34;
constexpr DWORD kDwmSystemBackdropType = 38;

// 系统的真实版本号：`GetVersionEx` 会按兼容性清单撒谎，`RtlGetVersion` 不会。
DWORD osBuildNumber() noexcept {
    static const DWORD cached = [] {
        using RtlGetVersionFn = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
        const HMODULE ntdll = ::GetModuleHandleW(L"ntdll.dll");
        if (ntdll == nullptr) {
            return DWORD{0};
        }
        const auto rtlGetVersion =
            reinterpret_cast<RtlGetVersionFn>(::GetProcAddress(ntdll, "RtlGetVersion"));
        if (rtlGetVersion == nullptr) {
            return DWORD{0};
        }
        RTL_OSVERSIONINFOW info{};
        info.dwOSVersionInfoSize = sizeof(info);
        if (rtlGetVersion(&info) != 0) {
            return DWORD{0};
        }
        return info.dwBuildNumber;
    }();
    return cached;
}

// 调用一次 DWM 属性；失败只记一条调试日志，不打断调用方。
void setDwmAttribute(HWND window, DWORD attribute, const void* value, DWORD size,
                     std::string_view what) {
    const HRESULT result = ::DwmSetWindowAttribute(window, attribute, value, size);
    if (FAILED(result)) {
        jewel::log(jewel::LogLevel::Debug,
                   std::string("DWM rejected ") + std::string(what) + " (0x" +
                       std::to_string(static_cast<unsigned long>(result)) + ")");
    }
}

// DWM 的圆角偏好取值，与 DWMWCP_* 一致：0 默认、1 直角、2 圆角、3 小圆角。
constexpr int cornerValue(WindowCornerPreference preference) {
    switch (preference) {
    case WindowCornerPreference::Default:
        return 0; // DWMWCP_DEFAULT
    case WindowCornerPreference::Square:
        return 1; // DWMWCP_DONOTROUND
    case WindowCornerPreference::Round:
        return 2; // DWMWCP_ROUND
    case WindowCornerPreference::Small:
        return 3; // DWMWCP_ROUNDSMALL
    }
    return 0;
}

constexpr int backdropValue(WindowBackdrop backdrop) {
    switch (backdrop) {
    case WindowBackdrop::None:
        return 1; // DWMSBT_NONE
    case WindowBackdrop::Mica:
        return 2; // DWMSBT_MAINWINDOW
    case WindowBackdrop::Acrylic:
        return 3; // DWMSBT_TRANSIENTWINDOW
    case WindowBackdrop::Tabbed:
        return 4; // DWMSBT_TABBEDWINDOW
    }
    return 1;
}

} // namespace

WindowCapabilities win32WindowCapabilities() noexcept {
    const DWORD build = osBuildNumber();
    WindowCapabilities capabilities;
    capabilities.darkTitleBar = build >= kDarkTitleBarBuild;
    capabilities.cornerPreference = build >= kWin11Build;
    capabilities.borderColor = build >= kWin11Build;
    capabilities.backdrop = build >= kWin11BackdropBuild;
    return capabilities;
}

void win32SetDarkTitleBar(HWND window, bool dark) noexcept {
    if (window == nullptr) {
        return;
    }
    const DWORD build = osBuildNumber();
    if (build < kDarkTitleBarBuild) {
        return;
    }
    // 早期 1809/1903 用 19 号属性，1909 起改为 20 号；两者都试一次最省事。
    BOOL value = dark ? TRUE : FALSE;
    const DWORD attribute =
        build >= kDarkTitleBarModernBuild ? kDwmUseImmersiveDarkMode : kDwmUseImmersiveDarkModeLegacy;
    setDwmAttribute(window, attribute, &value, sizeof(value), "dark title bar");
}

void win32SetCornerPreference(HWND window, WindowCornerPreference preference) noexcept {
    if (window == nullptr || osBuildNumber() < kWin11Build) {
        return;
    }
    const int value = cornerValue(preference);
    setDwmAttribute(window, kDwmWindowCornerPreference, &value, sizeof(value), "corner preference");
}

void win32SetBackdrop(HWND window, WindowBackdrop backdrop) noexcept {
    if (window == nullptr || osBuildNumber() < kWin11BackdropBuild) {
        return;
    }
    const int value = backdropValue(backdrop);
    setDwmAttribute(window, kDwmSystemBackdropType, &value, sizeof(value), "system backdrop");
}

void win32SetBorderColor(HWND window, std::uint32_t argb, bool enabled) noexcept {
    if (window == nullptr || osBuildNumber() < kWin11Build) {
        return;
    }
    // DWMWA_COLOR_DEFAULT 表示"交回系统决定"。
    constexpr std::uint32_t kColorDefault = 0xFFFFFFFFu;
    // DWM 的边框颜色是 0x00BBGGRR（COLORREF 布局），不是 ARGB。
    const std::uint32_t value = enabled ? ((argb & 0x000000FFu) << 16) | (argb & 0x0000FF00u) |
                                              ((argb & 0x00FF0000u) >> 16)
                                        : kColorDefault;
    setDwmAttribute(window, kDwmBorderColor, &value, sizeof(value), "border colour");
}

void win32BeginDrag(HWND window) noexcept {
    if (window == nullptr) {
        return;
    }
    // 左键没按下时不进入系统的移动循环：那个循环会等鼠标事件，没有按键时调用等于
    // 把调用线程挂住。WPF 的 DragMove() 同样在按键未按下时拒绝执行。
    if ((::GetKeyState(VK_LBUTTON) & 0x8000) == 0) {
        return;
    }
    // 释放指针捕获后再投递非客户区左键按下：系统由此进入自己的移动循环，直到用户
    // 松开按键。窗口随后收到的 WM_ENTERSIZEMOVE/WM_EXITSIZEMOVE 与拖动标题栏一致。
    ::ReleaseCapture();
    ::SendMessageW(window, WM_NCLBUTTONDOWN, HTCAPTION, 0);
}

} // namespace jewel::platform::win32
