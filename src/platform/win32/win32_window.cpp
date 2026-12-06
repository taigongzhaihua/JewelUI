#include <cmath>

#include "win32_internal.hpp"

namespace jewel::platform::win32 {

namespace {

// 帧请求消息：`requestFrame()` 用它把"再产出一帧"交给消息循环。
constexpr UINT kFrameRequestMessage = WM_APP + 1;

// 延迟帧请求用的定时器标识：与窗口的其他定时器互不干扰。
constexpr UINT_PTR kSettleTimerId = 2;

Size rectToDip(const RECT& rect, float dpiScale) noexcept {
    return Size{
        pixelsToDip(static_cast<float>(rect.right - rect.left), dpiScale),
        pixelsToDip(static_cast<float>(rect.bottom - rect.top), dpiScale),
    };
}

} // namespace

Win32Window::Win32Window(HWND handle, float dpiScale, Size minSize) noexcept
    : handle_(handle), dpiScale_(dpiScale > 0.0f ? dpiScale : 1.0f), minSize_(minSize) {
    input_.setDpiScale(dpiScale_);
    ::SetWindowLongPtrW(handle_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
}

Win32Window::~Win32Window() {
    if (handle_ != nullptr && !closed_) {
        ::DestroyWindow(handle_);
    }
    handle_ = nullptr;
}

LRESULT CALLBACK Win32Window::windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<Win32Window*>(::GetWindowLongPtrW(window, GWLP_USERDATA));
    if (self != nullptr) {
        if (const std::optional<LRESULT> result = self->handleMessage(message, wParam, lParam)) {
            return *result;
        }
    }
    return ::DefWindowProcW(window, message, wParam, lParam);
}

std::optional<LRESULT> Win32Window::handleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CLOSE:
        if (sink_ != nullptr) {
            sink_->onCloseRequested();
        }
        ::DestroyWindow(handle_);
        return 0;

    case WM_DESTROY:
        if (!closed_) {
            closed_ = true;
            unregisterWindowInstance();
        }
        return 0;

    case WM_SIZE:
        notifyResize();
        return 0;

    case WM_ENTERSIZEMOVE:
        if (sink_ != nullptr) {
            sink_->onResizeSession(true);
        }
        return 0;

    case WM_EXITSIZEMOVE:
        if (sink_ != nullptr) {
            sink_->onResizeSession(false);
        }
        return 0;

    case WM_ERASEBKGND:
        // The swapchain owns the client area; erasing would paint over it.
        return 1;

    case WM_PAINT: {
        // Nothing is drawn with GDI: validating the update region keeps the
        // window from repainting itself over the presented frame.
        PAINTSTRUCT paint{};
        ::BeginPaint(handle_, &paint);
        ::EndPaint(handle_, &paint);
        return 0;
    }

    case WM_DPICHANGED: {
        const UINT dpi = HIWORD(wParam);
        applyDpiChange(dpi, *reinterpret_cast<const RECT*>(lParam));
        return 0;
    }

    case WM_GETMINMAXINFO: {
        auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
        info->ptMinTrackSize.x = dipToPixels(minSize_.width, dpiScale_);
        info->ptMinTrackSize.y = dipToPixels(minSize_.height, dpiScale_);
        return 0;
    }

    case WM_SETFOCUS:
        if (sink_ != nullptr) {
            sink_->onFocusEvent(FocusEvent{true});
        }
        return 0;

    case WM_KILLFOCUS:
        if (sink_ != nullptr) {
            sink_->onFocusEvent(FocusEvent{false});
        }
        return 0;

    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP:
    case WM_XBUTTONDOWN:
    case WM_XBUTTONUP:
    case WM_MOUSEWHEEL: {
        if (!trackingMouse_) {
            // WM_MOUSELEAVE is only delivered once per TrackMouseEvent call, so the
            // window asks again after every leave.
            TRACKMOUSEEVENT track{};
            track.cbSize = sizeof(track);
            track.dwFlags = TME_LEAVE;
            track.hwndTrack = handle_;
            trackingMouse_ = ::TrackMouseEvent(&track) != FALSE;
        }
        const std::optional<PointerEvent> event =
            input_.pointerEvent(handle_, message, wParam, lParam);
        if (!event.has_value()) {
            return std::nullopt;
        }
        lastPointer_ = event->position;
        if (sink_ != nullptr) {
            sink_->onPointerEvent(*event);
        }
        return 0;
    }

    case WM_MOUSELEAVE: {
        trackingMouse_ = false;
        if (sink_ != nullptr) {
            PointerEvent event;
            event.action = PointerAction::Leave;
            event.position = lastPointer_;
            sink_->onPointerEvent(event);
        }
        return 0;
    }

    case kFrameRequestMessage: {
        frameRequested_.store(false);
        if (sink_ != nullptr) {
            sink_->onFrameTick();
        }
        return 0;
    }

    case WM_TIMER: {
        if (wParam == kSettleTimerId) {
            ::KillTimer(handle_, kSettleTimerId);
            if (sink_ != nullptr) {
                sink_->onFrameTick();
            }
            return 0;
        }
        return std::nullopt;
    }

    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP: {
        const std::optional<KeyEvent> event = input_.keyEvent(message, wParam, lParam);
        if (!event.has_value()) {
            return std::nullopt;
        }
        if (sink_ != nullptr) {
            sink_->onKeyEvent(*event);
        }
        return 0;
    }

    case WM_CHAR:
    case WM_SYSCHAR: {
        const std::optional<TextEvent> event = input_.textEvent(message, wParam);
        if (event.has_value() && sink_ != nullptr) {
            sink_->onTextEvent(*event);
        }
        return 0;
    }

    default:
        return std::nullopt;
    }
}

void Win32Window::applyDpiChange(UINT dpi, const RECT& suggested) {
    dpiScale_ = dpiScaleFromDpi(dpi);
    input_.setDpiScale(dpiScale_);

    ::SetWindowPos(handle_,
                   nullptr,
                   suggested.left,
                   suggested.top,
                   suggested.right - suggested.left,
                   suggested.bottom - suggested.top,
                   SWP_NOZORDER | SWP_NOACTIVATE);

    if (sink_ != nullptr) {
        sink_->onDpiChanged(dpiScale_);
    }
}

void Win32Window::notifyResize() {
    if (sink_ == nullptr) {
        return;
    }
    RECT client{};
    if (::GetClientRect(handle_, &client) != FALSE) {
        sink_->onResized(rectToDip(client, dpiScale_));
    }
}

NativeHandle Win32Window::nativeHandle() const {
    return NativeHandle{handle_};
}

NativeHandle Win32Window::createSurface(NativeHandle instance) {
    surfaceInstance_ = instance.value;
    return win32::createVulkanSurface(handle_, instance.value);
}

void Win32Window::destroySurface(NativeHandle surface) {
    win32::destroyVulkanSurface(surfaceInstance_, surface);
}

void Win32Window::show() {
    ::ShowWindow(handle_, SW_SHOWNORMAL);
    ::UpdateWindow(handle_);
}

void Win32Window::hide() {
    ::ShowWindow(handle_, SW_HIDE);
}

void Win32Window::close() {
    if (handle_ != nullptr) {
        ::DestroyWindow(handle_);
    }
}

bool Win32Window::isClosed() const {
    return closed_;
}

void Win32Window::setTitle(std::string_view title) {
    ::SetWindowTextW(handle_, toUtf16(title).c_str());
}

void Win32Window::setSize(Size size) {
    RECT rect{0, 0, dipToPixels(size.width, dpiScale_), dipToPixels(size.height, dpiScale_)};
    const UINT dpi = static_cast<UINT>(std::lround(dpiScale_ * kReferenceDpi));
    ::AdjustWindowRectExForDpi(&rect,
                               static_cast<DWORD>(::GetWindowLongPtrW(handle_, GWL_STYLE)),
                               FALSE,
                               static_cast<DWORD>(::GetWindowLongPtrW(handle_, GWL_EXSTYLE)),
                               dpi);
    ::SetWindowPos(handle_,
                   nullptr,
                   0,
                   0,
                   rect.right - rect.left,
                   rect.bottom - rect.top,
                   SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void Win32Window::setAlwaysOnTop(bool topmost) {
    ::SetWindowPos(handle_,
                   topmost ? HWND_TOPMOST : HWND_NOTOPMOST,
                   0,
                   0,
                   0,
                   0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

Size Win32Window::size() const {
    RECT rect{};
    ::GetWindowRect(handle_, &rect);
    return rectToDip(rect, dpiScale_);
}

Size Win32Window::clientSize() const {
    RECT rect{};
    ::GetClientRect(handle_, &rect);
    return rectToDip(rect, dpiScale_);
}

float Win32Window::dpiScale() const {
    return dpiScale_;
}

DisplayInfo Win32Window::display() const {
    return displayInfoFor(handle_);
}

void Win32Window::setInputSink(IInputSink* sink) {
    sink_ = sink;
}

void Win32Window::requestFrame() {
    if (handle_ == nullptr) {
        return;
    }
    // 先置位再投递：消息处理函数负责清位。反过来的话，渲染线程可能在投递之后、
    // 置位之前被 UI 线程的处理函数清掉标记，队列里没有消息而标记永远是 `true`，
    // 之后所有帧请求都被当成重复请求丢弃——窗口从此只在强制路径上重绘。
    if (frameRequested_.exchange(true)) {
        return;
    }
    if (::PostMessageW(handle_, kFrameRequestMessage, 0, 0) == FALSE) {
        frameRequested_.store(false);
    }
}

void Win32Window::requestFrameAfter(std::uint32_t delayMs) {
    if (handle_ == nullptr) {
        return;
    }
    // 同一个标识再次调用只是把截止时间往后推，不会堆积定时器；因此这里不需要
    // "已经排过队"的标志，反复调用永远安全。
    ::SetTimer(handle_, kSettleTimerId, delayMs, nullptr);
}

} // namespace jewel::platform::win32
