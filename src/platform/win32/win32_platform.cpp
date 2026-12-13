#include "win32_internal.hpp"

// CommandLineToArgvW: WIN32_LEAN_AND_MEAN hides shlobj/shellapi declarations.
#include <shellapi.h>

#include <objbase.h>

#include <atomic>
#include <cmath>
#include <string>

#include <jewel/core/log.hpp>

namespace jewel::platform::win32 {

const wchar_t* const kWindowClassName = L"JewelUI.Window";

namespace {

std::atomic<int> g_liveWindows{0};
std::atomic<bool> g_windowClassRegistered{false};

// 浮层窗口单独一个窗口类：`CS_DROPSHADOW` 让系统给菜单、提示条这类窗口画一圈软阴影。
// 它们没有边框，DWM 不会自动给阴影，而"浮起来"这件事全靠它；普通窗口有系统边框与 DWM
// 阴影，不需要（也不该）再叠一层。
constexpr const wchar_t* kPopupWindowClassName = L"JewelUI.PopupWindow";

bool ensureWindowClass(HINSTANCE instance) {
    if (g_windowClassRegistered.load(std::memory_order_acquire)) {
        return true;
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    // A GPU-presented window must never let GDI paint its client area: a class
    // background brush plus CS_HREDRAW/CS_VREDRAW repaints on every size change
    // and flashes over the presented frame during an interactive resize.
    windowClass.style = 0;
    windowClass.lpfnWndProc = &Win32Window::windowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = nullptr;
    windowClass.lpszClassName = kWindowClassName;

    if (::RegisterClassExW(&windowClass) == 0 &&
        ::GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        log(LogLevel::Error,
            "RegisterClassExW failed with error " + std::to_string(::GetLastError()));
        return false;
    }

    // 同一个窗口过程、只多一个 `CS_DROPSHADOW`。
    windowClass.style = CS_DROPSHADOW;
    windowClass.lpszClassName = kPopupWindowClassName;
    if (::RegisterClassExW(&windowClass) == 0 &&
        ::GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        log(LogLevel::Error,
            "RegisterClassExW for popups failed with error " + std::to_string(::GetLastError()));
        return false;
    }

    g_windowClassRegistered.store(true, std::memory_order_release);
    return true;
}

DWORD styleFor(WindowMode mode) noexcept {
    switch (mode) {
    case WindowMode::Normal:
        return WS_OVERLAPPEDWINDOW;
    case WindowMode::TitleBarless:
        return WS_POPUP | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
    case WindowMode::Borderless:
    case WindowMode::Popup:
        return WS_POPUP;
    case WindowMode::ToolWindow:
        return WS_OVERLAPPEDWINDOW;
    }
    return WS_OVERLAPPEDWINDOW;
}

DWORD extendedStyleFor(const WindowDesc& desc) noexcept {
    DWORD exStyle = 0;
    if (desc.mode == WindowMode::Popup || desc.mode == WindowMode::ToolWindow) {
        exStyle |= WS_EX_TOOLWINDOW;
    }
    if (desc.alwaysOnTop) {
        exStyle |= WS_EX_TOPMOST;
    }
    if (!desc.activatesOnShow) {
        // 浮层用整个窗口都不参与激活，而不只是"显示时不激活"：否则用户点它一下，
        // 焦点就跑到提示条上去了。
        exStyle |= WS_EX_NOACTIVATE;
    }
    if (desc.ignoresPointer) {
        // 提示条不吃鼠标：事件穿透到它下面的窗口，悬停状态因此不会因为提示条出现而中断。
        exStyle |= WS_EX_TRANSPARENT;
    }
    return exStyle;
}

} // namespace

std::wstring toUtf16(std::string_view utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int length = ::MultiByteToWideChar(CP_UTF8, 0, utf8.data(),
                                             static_cast<int>(utf8.size()), nullptr, 0);
    if (length <= 0) {
        return {};
    }
    std::wstring result(static_cast<std::size_t>(length), L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), result.data(),
                          length);
    return result;
}

std::string toUtf8(std::wstring_view utf16) {
    if (utf16.empty()) {
        return {};
    }
    const int length = ::WideCharToMultiByte(CP_UTF8, 0, utf16.data(),
                                             static_cast<int>(utf16.size()), nullptr, 0, nullptr,
                                             nullptr);
    if (length <= 0) {
        return {};
    }
    std::string result(static_cast<std::size_t>(length), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, utf16.data(), static_cast<int>(utf16.size()), result.data(),
                          length, nullptr, nullptr);
    return result;
}

void registerWindowInstance() {
    g_liveWindows.fetch_add(1, std::memory_order_relaxed);
}

void unregisterWindowInstance() {
    if (g_liveWindows.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        ::PostQuitMessage(0);
    }
}

Win32Platform::~Win32Platform() {
    shutdown();
}

jewel::Result<void> Win32Platform::initialize(const PlatformInit& init) {
    if (initialized_) {
        return {};
    }

    if (init.enableDpiAwareness) {
        if (::SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) == FALSE) {
            const DWORD error = ::GetLastError();
            // ERROR_ACCESS_DENIED means the manifest already set awareness.
            if (error != ERROR_ACCESS_DENIED) {
                log(LogLevel::Warning,
                    "SetProcessDpiAwarenessContext failed with error " + std::to_string(error));
            }
        }
    }

    if (init.initializeCom) {
        const HRESULT result = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (SUCCEEDED(result)) {
            comInitialized_ = true;
        } else if (result != RPC_E_CHANGED_MODE) {
            return Error{ErrorCode::Internal,
                         "CoInitializeEx failed with HRESULT " + std::to_string(result)};
        }
    }

    if (!ensureWindowClass(::GetModuleHandleW(nullptr))) {
        return Error{ErrorCode::Internal, "failed to register the JewelUI window class"};
    }

    uiThreadId_ = ::GetCurrentThreadId();
    initialized_ = true;
    return {};
}

void Win32Platform::shutdown() {
    if (comInitialized_) {
        ::CoUninitialize();
        comInitialized_ = false;
    }
    initialized_ = false;
}

std::unique_ptr<IWindow> Win32Platform::createWindow(const WindowDesc& desc) {
    if (!initialized_) {
        log(LogLevel::Error, "Win32Platform::createWindow called before initialize()");
        return nullptr;
    }

    const float systemScale = dpiScaleFromDpi(::GetDpiForSystem());
    const UINT systemDpi = static_cast<UINT>(std::lround(systemScale * kReferenceDpi));

    DWORD style = styleFor(desc.mode);
    const DWORD exStyle = extendedStyleFor(desc);
    if (!desc.resizable) {
        style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    }

    RECT rect{0, 0, dipToPixels(desc.size.width, systemScale),
              dipToPixels(desc.size.height, systemScale)};
    ::AdjustWindowRectExForDpi(&rect, style, FALSE, exStyle, systemDpi);
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;

    int x = CW_USEDEFAULT;
    int y = CW_USEDEFAULT;
    if (desc.centered) {
        RECT workArea{};
        ::SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
        x = workArea.left + ((workArea.right - workArea.left) - width) / 2;
        y = workArea.top + ((workArea.bottom - workArea.top) - height) / 2;
    }

    const std::wstring title = toUtf16(desc.title);
    // 归属窗口交给系统当父窗口：浮层因此永远在归属窗口之上、随它最小化，也不会
    // 出现在任务栏里。所有权仍在调用方，系统不会替我们销毁任何一边。
    const HWND owner = static_cast<HWND>(desc.owner.value);
    // 浮层用带 `CS_DROPSHADOW` 的窗口类：没有边框的窗口只有靠这圈系统阴影才有层次。
    const wchar_t* className =
        desc.mode == WindowMode::Popup ? kPopupWindowClassName : kWindowClassName;
    const HWND handle =
        ::CreateWindowExW(exStyle, className, title.c_str(), style, x, y, width, height,
                          owner, nullptr, ::GetModuleHandleW(nullptr), nullptr);
    if (handle == nullptr) {
        log(LogLevel::Error,
            "CreateWindowExW failed with error " + std::to_string(::GetLastError()));
        return nullptr;
    }

    registerWindowInstance();
    auto window = std::make_unique<Win32Window>(handle, windowDpiScale(handle), desc.minSize,
                                               desc.mode, desc.activatesOnShow);
    if (desc.position.has_value()) {
        // 创建时的 DPI 只对默认显示器成立；落点可能在别的显示器上，所以统一走
        // `setPosition()` 那一趟换算 + 夹紧。
        window->setPosition(*desc.position);
    }
    return window;
}

void Win32Platform::runMessageLoop() {
    MSG message{};
    while (::GetMessageW(&message, nullptr, 0, 0) > 0) {
        ::TranslateMessage(&message);
        ::DispatchMessageW(&message);
    }
}

void Win32Platform::quit(int exitCode) {
    if (uiThreadId_ == 0) {
        ::PostQuitMessage(exitCode);
        return;
    }
    // PostQuitMessage() only reaches the calling thread's queue, so post WM_QUIT
    // to the thread that owns the message loop.
    if (::PostThreadMessageW(uiThreadId_, WM_QUIT, static_cast<WPARAM>(exitCode), 0) == FALSE) {
        log(LogLevel::Warning,
            "PostThreadMessageW(WM_QUIT) failed with error " + std::to_string(::GetLastError()));
    }
}

} // namespace jewel::platform::win32

namespace jewel::platform {

std::unique_ptr<IPlatform> createPlatform() {
    return std::make_unique<win32::Win32Platform>();
}

std::vector<std::string> commandLineArguments() {
    int count = 0;
    wchar_t** arguments = ::CommandLineToArgvW(::GetCommandLineW(), &count);
    if (arguments == nullptr) {
        return {};
    }

    std::vector<std::string> result;
    result.reserve(static_cast<std::size_t>(count));
    for (int index = 0; index < count; ++index) {
        result.push_back(win32::toUtf8(arguments[index]));
    }

    ::LocalFree(arguments);
    return result;
}

} // namespace jewel::platform
