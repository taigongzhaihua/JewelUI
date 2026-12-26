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

// 线程消息：让阻塞在 GetMessageW 上的 UI 线程走完一轮消息循环，由派发后钩子抽取
// Dispatcher 队列。窗口消息由 `win32_window.cpp` 的帧消息占用 WM_APP+1。
constexpr UINT kDispatcherWakeMessage = WM_APP + 2;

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

    g_windowClassRegistered.store(true, std::memory_order_release);
    return true;
}

DWORD styleFor(WindowMode mode) noexcept {
    switch (mode) {
    case WindowMode::Normal:
    case WindowMode::TitleBarless:
        // 保留 WS_CAPTION 让系统接管窗口过渡动画；自绘标题栏只改变非客户区几何。
        return WS_OVERLAPPEDWINDOW;
    case WindowMode::Borderless:
        return WS_POPUP;
    case WindowMode::Popup:
        // 浮层同样要 frame：菜单、提示条那一圈柔和阴影与 Win11 圆角都是 DWM 画的，而它
        // 只给有 frame 的窗口画。客户区照样铺满（见 `WM_NCCALCSIZE`），因此用户抓不到
        // 边框、也拖不动尺寸。
        return WS_POPUP | WS_THICKFRAME | WS_SYSMENU;
    case WindowMode::ToolWindow:
        return WS_OVERLAPPEDWINDOW;
    }
    return WS_OVERLAPPEDWINDOW;
}

// 逐像素透明的窗口不能有 frame：分层窗口的剪影完全由位图的 alpha 决定，DWM 再叠一圈
// 圆角与投影只会把锯齿糊在内容外围。
DWORD transparentStyleFor(WindowMode mode) noexcept {
    switch (mode) {
    case WindowMode::Popup:
    case WindowMode::Borderless:
    case WindowMode::TitleBarless:
        return WS_POPUP;
    default:
        return styleFor(mode);
    }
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
    if (desc.transparent) {
        // 分层窗口：系统不再给圆角与投影，剪影完全由我们提交的位图 alpha 决定。
        exStyle |= WS_EX_LAYERED;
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

    uiThreadId_.store(::GetCurrentThreadId(), std::memory_order_release);
    // PostThreadMessageW() 在线程还没有消息队列时失败；先做一次不取走消息的探查建好队列。
    MSG queueProbe{};
    ::PeekMessageW(&queueProbe, nullptr, 0, 0, PM_NOREMOVE);
    initialized_ = true;
    return {};
}

void Win32Platform::shutdown() {
    // 先停掉唤醒入口：后台线程可能还持有唤醒回调的副本，关闭之后它必须变成空操作。
    uiThreadId_.store(0, std::memory_order_release);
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

    DWORD style = desc.transparent ? transparentStyleFor(desc.mode) : styleFor(desc.mode);
    const DWORD exStyle = extendedStyleFor(desc);
    // 浮层的 frame 不是给用户抓的，是给 DWM 决定圆角与投影的：客户区铺满整个窗口（见
    // `WM_NCCALCSIZE`），用户本来也抓不到边框，所以这里不能把 `WS_THICKFRAME` 摘掉。
    const bool frameIsForDwm = desc.mode == WindowMode::Popup && !desc.transparent;
    if (!desc.resizable && !frameIsForDwm) {
        style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    }

    RECT rect{0, 0, dipToPixels(desc.size.width, systemScale),
              dipToPixels(desc.size.height, systemScale)};
    adjustClientRect(rect, desc.mode, style, exStyle, systemDpi);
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
    const HWND handle =
        ::CreateWindowExW(exStyle, kWindowClassName, title.c_str(), style, x, y, width, height,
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
    messageLoopRunning_.store(true, std::memory_order_release);
    // 进入循环前已经请求退出（例如 onStart 里调用 requestExit）：不阻塞等待消息。
    if (quitRequested_.exchange(false, std::memory_order_acq_rel)) {
        messageLoopRunning_.store(false, std::memory_order_release);
        discardQuitMessages();
        return;
    }
    MSG message{};
    while (::GetMessageW(&message, nullptr, 0, 0) > 0) {
        ::TranslateMessage(&message);
        ::DispatchMessageW(&message);
        // 消息派发返回之后才执行挂起的界面收尾：事件回调里关掉的窗口不能当场销毁
        // 原生对象，它的消息处理还在调用栈上。
        if (dispatchHook_) {
            dispatchHook_();
        }
    }
    quitRequested_.store(false, std::memory_order_release);
    messageLoopRunning_.store(false, std::memory_order_release);
    // 多次 requestExit 或入口处的并发 quit() 可能在队列里留下多余的 WM_QUIT；不清掉
    // 会提前结束同一线程上的下一次消息循环。
    discardQuitMessages();
}

void Win32Platform::discardQuitMessages() noexcept {
    MSG pending{};
    while (::PeekMessageW(&pending, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE) != FALSE) {
    }
}

void Win32Platform::setMessageDispatchHook(std::function<void()> hook) {
    dispatchHook_ = std::move(hook);
}

void Win32Platform::quit(int exitCode) {
    const DWORD threadId = uiThreadId_.load(std::memory_order_acquire);
    if (threadId == 0) {
        ::PostQuitMessage(exitCode);
        return;
    }
    // 循环尚未运行时只记下请求，由 `runMessageLoop()` 入口直接返回；此时向线程队列里
    // 塞 WM_QUIT 会留在队列里，把同一线程上的下一次消息循环提前结束。
    const bool wasRequested = quitRequested_.exchange(true, std::memory_order_acq_rel);
    if (wasRequested || !messageLoopRunning_.load(std::memory_order_acquire)) {
        return;
    }
    // PostQuitMessage() only reaches the calling thread's queue, so post WM_QUIT
    // to the thread that owns the message loop.
    if (::PostThreadMessageW(threadId, WM_QUIT, static_cast<WPARAM>(exitCode), 0) == FALSE) {
        log(LogLevel::Warning,
            "PostThreadMessageW(WM_QUIT) failed with error " + std::to_string(::GetLastError()));
    }
}

void Win32Platform::wake() {
    const DWORD threadId = uiThreadId_.load(std::memory_order_acquire);
    if (threadId == 0) {
        return;
    }
    // 唤醒消息不携带窗口句柄，DispatchMessageW 不会把它交给窗口过程；消息循环返回后
    // 仍会调用派发后钩子，由上层抽取 Dispatcher 队列。重复投递无副作用。
    if (::PostThreadMessageW(threadId, kDispatcherWakeMessage, 0, 0) == FALSE) {
        log(LogLevel::Debug,
            "PostThreadMessageW(wake) failed with error " + std::to_string(::GetLastError()));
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
