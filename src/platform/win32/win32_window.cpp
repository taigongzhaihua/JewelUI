#include <algorithm>
#include <cmath>
#include <string>

#include "win32_internal.hpp"

#include <imm.h>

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

// 每种指针按键在 `heldButtons_` 里的位：同一时刻可能按着不止一个键。
std::uint32_t buttonBit(PointerButton button) noexcept {
    switch (button) {
    case PointerButton::Left:
        return 1u << 0;
    case PointerButton::Right:
        return 1u << 1;
    case PointerButton::Middle:
        return 1u << 2;
    case PointerButton::X1:
        return 1u << 3;
    case PointerButton::X2:
        return 1u << 4;
    case PointerButton::None:
        break;
    }
    return 0u;
}

// 形状到系统指针资源的映射。`LoadCursorW` 返回的句柄带着用户在辅助功能里设定的
// 大小与配色，因此这里只选形状。
LPCWSTR cursorIdentifier(CursorShape shape) noexcept {
    switch (shape) {
    case CursorShape::IBeam:
        return IDC_IBEAM;
    case CursorShape::Hand:
        return IDC_HAND;
    case CursorShape::Crosshair:
        return IDC_CROSS;
    case CursorShape::ResizeHorizontal:
        return IDC_SIZEWE;
    case CursorShape::ResizeVertical:
        return IDC_SIZENS;
    case CursorShape::NotAllowed:
        return IDC_NO;
    case CursorShape::Arrow:
        break;
    }
    return IDC_ARROW;
}

// 读取输入法组合上下文里的一段字符串（组合串或提交结果），转成 UTF-8。
std::string compositionString(HIMC context, DWORD kind) {
    const LONG bytes = ::ImmGetCompositionStringW(context, kind, nullptr, 0);
    if (bytes <= 0) {
        return {};
    }
    std::wstring text(static_cast<std::size_t>(bytes) / sizeof(wchar_t), L'\0');
    const LONG copied = ::ImmGetCompositionStringW(
        context, kind, text.data(), static_cast<DWORD>(text.size() * sizeof(wchar_t)));
    if (copied <= 0) {
        return {};
    }
    text.resize(static_cast<std::size_t>(copied) / sizeof(wchar_t));
    return toUtf8(text);
}

// 系统界面字体：只用来给输入法一个"度量参照"，显示的字形仍由我们自己画。
//
// 高度会按光标行高覆盖，字体名沿用系统 UI 字体，因此这里不需要知道设计语言用的是什么
// 字体，也不会把某个字体名硬编码进平台层。
const LOGFONTW& messageFont() {
    static const LOGFONTW font = [] {
        LOGFONTW value{};
        NONCLIENTMETRICSW metrics{};
        metrics.cbSize = sizeof(metrics);
        if (::SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0) !=
            FALSE) {
            value = metrics.lfMessageFont;
        } else {
            value.lfCharSet = DEFAULT_CHARSET;
            value.lfQuality = CLEARTYPE_QUALITY;
        }
        return value;
    }();
    return font;
}

} // namespace

Win32Window::Win32Window(HWND handle, float dpiScale, Size minSize, WindowMode mode,
                         bool activatesOnShow) noexcept
    : handle_(handle),
      dpiScale_(dpiScale > 0.0f ? dpiScale : 1.0f),
      minSize_(minSize),
      mode_(mode),
      activates_(activatesOnShow) {
    input_.setDpiScale(dpiScale_);
    ::SetWindowLongPtrW(handle_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    if (mode_ == WindowMode::Popup) {
        // "客户区铺满整个窗口"这条规则靠 `WM_NCCALCSIZE` 落地，而创建窗口时这个实例还没挂上
        // （窗口过程拿不到 `this`，只能走默认处理），客户区因此被画框缩进一圈。强制让系统
        // 重算一次非客户区，这条规则才会生效。
        ::SetWindowPos(handle_, nullptr, 0, 0, 0, 0,
                       SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                           SWP_NOACTIVATE);
    }
}

Win32Window::~Win32Window() {
    if (layerBitmap_ != nullptr) {
        ::DeleteObject(layerBitmap_);
        layerBitmap_ = nullptr;
    }
    if (layerDc_ != nullptr) {
        ::DeleteDC(layerDc_);
        layerDc_ = nullptr;
    }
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

    case WM_NCCALCSIZE:
        // 浮层：客户区铺满整个窗口矩形，边框只留给 DWM 决定圆角与投影。两种入参都要处理
        // ——`wParam == TRUE` 时 `rgrc[0]` 进来就是窗口矩形，原样交出即可；`wParam == FALSE`
        // 时给的是一个普通矩形，要自己填成整个窗口，否则系统会按 frame 缩进几像素，客户区
        // 比窗口小一圈（表现为"设了 420 宽，量出来 418"，内容于是意外换行）。
        if (mode_ == WindowMode::Popup) {
            if (wParam != FALSE) {
                return 0;
            }
            ::GetWindowRect(handle_, reinterpret_cast<RECT*>(lParam));
            return 0;
        }
        // Win11 会给无标题栏窗口在顶部多留一条非客户区，看起来顶边明显比其余三边宽。
        // 让系统照常算边框（左右与底部保留原生的缩放边框与阴影），只把客户区的上边界
        // 收回到窗口边缘。最大化时窗口本身被系统外扩了一圈，保持系统的结果。
        if (wParam != FALSE && mode_ == WindowMode::TitleBarless &&
            (::GetWindowLongPtrW(handle_, GWL_STYLE) & WS_MAXIMIZE) == 0) {
            auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
            const LONG windowTop = params->rgrc[0].top;
            ::DefWindowProcW(handle_, message, wParam, lParam);
            params->rgrc[0].top = windowTop;
            return 0;
        }
        return std::nullopt;

    case WM_NCHITTEST:
        // 顶边不再是系统划分的非客户区，缩放命中要自己补上；其余三边仍由系统负责。
        if (mode_ == WindowMode::TitleBarless) {
            if (const std::optional<LRESULT> hit = resizeHitTest(lParam); hit.has_value()) {
                return hit;
            }
        }
        return std::nullopt;

    case WM_MOUSEACTIVATE:
        // 提示条、菜单这类浮层被点到时不该把焦点从用户正在操作的地方抢走：
        // 返回 MA_NOACTIVATE 让这一下点击照常送达，但激活状态不变。
        if (!activates_) {
            return MA_NOACTIVATE;
        }
        return std::nullopt;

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
        const std::uint32_t bit = buttonBit(event->button);
        if (event->action == PointerAction::Down) {
            heldButtons_ |= bit;
            if (!capturingMouse_) {
                // 按着的时候由窗口拿着系统鼠标捕获：指针拖出客户区（甚至拖出窗口）以后，
                // 移动与松开仍然送到这里。没有这一步，窗口外的松开送不到，按下它的控件
                // 就会一直停在按下态。
                ::SetCapture(handle_);
                capturingMouse_ = ::GetCapture() == handle_;
            }
        }
        if (sink_ != nullptr) {
            sink_->onPointerEvent(*event);
        }
        if (event->action == PointerAction::Up) {
            heldButtons_ &= ~bit;
            if (capturingMouse_ && heldButtons_ == 0) {
                capturingMouse_ = false;
                // 松开后重新按需跟踪离窗：捕获期间系统不发 `WM_MOUSELEAVE`，这个标记留着
                // 为真会让下一次真正离窗收不到离开。
                trackingMouse_ = false;
                if (::GetCapture() == handle_) {
                    ::ReleaseCapture();
                }
            }
        }
        return 0;
    }

    case WM_CAPTURECHANGED:
        // 系统把鼠标捕获收走了（别的窗口拿去、窗口被停用、本窗口的拖动开始）：之后不会
        // 再有松开送到这里。这时还按着的按键等于这次按下被取消——告诉输入层，按下它的
        // 控件才会把按下态收回去。
        if (capturingMouse_) {
            capturingMouse_ = false;
            heldButtons_ = 0;
            trackingMouse_ = false;
            if (sink_ != nullptr) {
                PointerEvent event;
                event.action = PointerAction::Cancel;
                event.position = lastPointer_;
                event.modifiers = InputTranslator::modifierState();
                sink_->onPointerEvent(event);
            }
        }
        return 0;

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

    case WM_SETCURSOR: {
        // 只有客户区归我们管；边框与标题栏交给 DefWindowProc，缩放窗口时的指针
        // 因此不会被这里的形状覆盖。
        if (LOWORD(lParam) != HTCLIENT) {
            return std::nullopt;
        }
        ::SetCursor(::LoadCursorW(nullptr, cursorIdentifier(cursor_)));
        return TRUE;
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
        // 组合期间按键属于输入法（退格在删拼音、回车在提交候选），控件不能再动文本。
        if (composing_) {
            return std::nullopt;
        }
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

    case WM_IME_STARTCOMPOSITION:
        composing_ = true;
        resultDelivered_ = false;
        // 组合窗与候选窗的位置都在这时被输入法读取：把控件最后报告的光标位置再送一次。
        applyImeCaret();
        return 0;

    case WM_IME_REQUEST: {
        if (wParam != IMR_QUERYCHARPOSITION || lParam == 0 || !hasImeCaret_) {
            return std::nullopt;
        }
        // 输入法问"光标在哪"。这条路必须自己回答：微软拼音是 TSF 输入法，经 IMM32
        // 兼容层跑在普通窗口里时不认 `ImmSetCandidateWindow`，而是照这个回答摆候选窗；
        // 不回它，输入法只能自己猜，候选窗就跑到离光标很远的地方。
        // 坐标一律是屏幕像素，`ptCurrentPos` 指光标所在字符的左上角。
        auto* position = reinterpret_cast<IMECHARPOSITION*>(lParam);
        if (position->dwSize < sizeof(IMECHARPOSITION)) {
            return std::nullopt;
        }
        const RECT caret = screenCaretRect();
        RECT document{0, 0, 0, 0};
        ::GetClientRect(handle_, &document);
        ::ClientToScreen(handle_, reinterpret_cast<POINT*>(&document.left));
        ::ClientToScreen(handle_, reinterpret_cast<POINT*>(&document.right));
        // 字符下标只服务于重转换（把已提交的文字再交给输入法编辑），我们没有这条
        // 通道，位置信息全在 `pt` 与 `cLineHeight` 里，因此填 0。
        position->dwCharPos = 0;
        position->pt = POINT{caret.left, caret.top};
        position->cLineHeight = static_cast<UINT>(caret.bottom - caret.top);
        position->rcDocument = document;
        return TRUE;
    }

    case WM_IME_SETCONTEXT: {
        // 组合串由控件就地绘制（带下划线），不要输入法再画一个悬浮的组合窗。
        // 候选窗、状态窗等其余 UI 位保持原样。
        auto flags = static_cast<DWORD>(lParam);
        flags &= ~static_cast<DWORD>(ISC_SHOWUICOMPOSITIONWINDOW);
        return ::DefWindowProcW(handle_, message, wParam, static_cast<LPARAM>(flags));
    }

    case WM_IME_COMPOSITION: {
        composing_ = true;
        HIMC context = ::ImmGetContext(handle_);
        if (context == nullptr) {
            // 拿不到上下文时把消息交回默认处理：宁可重复也不能把用户输入吞掉。
            composing_ = false;
            return std::nullopt;
        }
        std::optional<TextEvent> event;
        if ((lParam & GCS_RESULTSTR) != 0) {
            // 提交：组合串换成最终文本，之后的 WM_IME_CHAR 是同一段内容，不再重复插入。
            event = TextEvent{compositionString(context, GCS_RESULTSTR), false};
            resultDelivered_ = true;
            // 提交即结束这一轮组合：即使 `ENDCOMPOSITION` 没来，按键也必须回到控件。
            composing_ = false;
        } else if ((lParam & GCS_COMPSTR) != 0) {
            event = TextEvent{compositionString(context, GCS_COMPSTR), true};
        }
        ::ImmReleaseContext(handle_, context);
        if (event.has_value() && sink_ != nullptr) {
            sink_->onTextEvent(*event);
        }
        return 0;
    }

    case WM_IME_ENDCOMPOSITION: {
        composing_ = false;
        // 组合结束：让控件清掉组合串。取消组合（Esc）时没有提交事件，也要清干净。
        if (sink_ != nullptr) {
            sink_->onTextEvent(TextEvent{std::string{}, true});
        }
        resultDelivered_ = false;
        return 0;
    }

    case WM_IME_CHAR:
        // 组合结果已经从 `WM_IME_COMPOSITION`（GCS_RESULTSTR）取过；这里若交给
        // DefWindowProc，它会再翻成 WM_CHAR，同一段文本会被插两次。没有组合的
        // 输入法仍走 WM_IME_CHAR（直接输入模式），那时按单个 UTF-16 单元转出去。
        if (!resultDelivered_ && sink_ != nullptr) {
            const std::optional<TextEvent> event = input_.textEvent(WM_CHAR, wParam);
            if (event.has_value()) {
                sink_->onTextEvent(*event);
            }
        }
        return 0;

    case WM_INPUTLANGCHANGE:
        return std::nullopt;

    case WM_UNICHAR:
        return std::nullopt;

    default:
        return std::nullopt;
    }
}

void Win32Window::applyDpiChange(UINT dpi, const RECT& suggested) {
    // 应用显式摆过位置的窗口（浮层贴着锚点）不该被系统挪动：`WM_DPICHANGED` 建议的矩形按
    // 新 DPI 的边框重算过，left/top 会差几个像素——浮层于是悄悄偏离锚点。记住客户区原点，
    // 换完 DPI 再摆回去。
    const bool keepOrigin = explicitPosition_;
    const Point origin = keepOrigin ? position() : Point{};
    dpiScale_ = dpiScaleFromDpi(dpi);
    input_.setDpiScale(dpiScale_);

    ::SetWindowPos(handle_,
                   nullptr,
                   suggested.left,
                   suggested.top,
                   suggested.right - suggested.left,
                   suggested.bottom - suggested.top,
                   SWP_NOZORDER | SWP_NOACTIVATE);
    if (keepOrigin) {
        setPosition(origin);
    }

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
    // 浮层不抢焦点：`SW_SHOWNOACTIVATE` 把它显示出来，激活状态与键盘焦点留在原处
    // （配合 `WS_EX_NOACTIVATE` 与下面 `WM_MOUSEACTIVATE` 的处理）。
    ::ShowWindow(handle_, activates_ ? SW_SHOWNORMAL : SW_SHOWNOACTIVATE);
    ::UpdateWindow(handle_);
}

void Win32Window::hide() {
    ::ShowWindow(handle_, SW_HIDE);
}

void Win32Window::setEnabled(bool enabled) {
    if (handle_ != nullptr && !closed_) {
        ::EnableWindow(handle_, enabled ? TRUE : FALSE);
    }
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
    if (mode_ != WindowMode::Popup) {
        // 浮层的客户区等于窗口矩形（`WM_NCCALCSIZE` 铺满），不需要加非客户区；其余窗口
        // 要把边框算进去，客户区才是要求的尺寸。
        const UINT dpi = static_cast<UINT>(std::lround(dpiScale_ * kReferenceDpi));
        ::AdjustWindowRectExForDpi(&rect,
                                   static_cast<DWORD>(::GetWindowLongPtrW(handle_, GWL_STYLE)),
                                   FALSE,
                                   static_cast<DWORD>(::GetWindowLongPtrW(handle_, GWL_EXSTYLE)),
                                   dpi);
    }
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

void Win32Window::moveClientTo(Point position) {
    // 客户区左上角对窗口矩形有偏移（有边框的窗口才有）。系统只能摆窗口矩形，因此
    // 先问一遍边框尺寸，再把客户区摆到要求的位置。浮层的客户区就是窗口矩形，没有偏移。
    RECT frame{0, 0, 0, 0};
    if (mode_ != WindowMode::Popup) {
        const UINT dpi = static_cast<UINT>(std::lround(dpiScale_ * kReferenceDpi));
        ::AdjustWindowRectExForDpi(&frame,
                                   static_cast<DWORD>(::GetWindowLongPtrW(handle_, GWL_STYLE)),
                                   FALSE,
                                   static_cast<DWORD>(::GetWindowLongPtrW(handle_, GWL_EXSTYLE)),
                                   dpi);
    }
    ::SetWindowPos(handle_,
                   nullptr,
                   dipToPixels(position.x, dpiScale_) + frame.left,
                   dipToPixels(position.y, dpiScale_) + frame.top,
                   0,
                   0,
                   SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void Win32Window::setPosition(Point position) {
    if (handle_ == nullptr) {
        return;
    }
    explicitPosition_ = true;
    // 先按当前 DPI 换算成像素挪过去，再按落点所在显示器的工作区夹紧一次。分两步是因为
    // 跨显示器时两边的 DPI 不同：DIP→像素只有一个正确答案，而它取决于落点。
    moveClientTo(position);
    const DisplayInfo info = displayInfoFor(handle_);
    const Rect& area = info.workArea;
    if (!(area.width > 0.0f) || !(area.height > 0.0f)) {
        return;
    }
    const Size extent = size();
    // 窗口比工作区还大时只夹紧左上角：右下角溢出是内容自己的事，不该把标题栏推到屏幕外。
    const float furthestX = area.x + (std::max)(area.width - extent.width, 0.0f);
    const float furthestY = area.y + (std::max)(area.height - extent.height, 0.0f);
    const Point clamped{std::clamp(position.x, area.x, furthestX),
                        std::clamp(position.y, area.y, furthestY)};
    if (!(clamped == position)) {
        moveClientTo(clamped);
    }
}

Point Win32Window::position() const {
    POINT origin{0, 0};
    ::ClientToScreen(handle_, &origin);
    return Point{pixelsToDip(static_cast<float>(origin.x), dpiScale_),
                 pixelsToDip(static_cast<float>(origin.y), dpiScale_)};
}

void Win32Window::presentBitmap(std::span<const std::uint8_t> pixels,
                                std::uint32_t width,
                                std::uint32_t height) {
    if (handle_ == nullptr || width == 0 || height == 0) {
        return;
    }
    const std::size_t needed = static_cast<std::size_t>(width) * height * 4U;
    if (pixels.size() < needed) {
        return;
    }
    // 位图按尺寸复用：提示条、菜单这类浮层尺寸稳定，反复建 DIB 只是白扔内存。
    if (layerDc_ == nullptr || layerWidth_ != width || layerHeight_ != height) {
        if (layerBitmap_ != nullptr) {
            ::DeleteObject(layerBitmap_);
            layerBitmap_ = nullptr;
        }
        layerBits_ = nullptr;
        if (layerDc_ == nullptr) {
            layerDc_ = ::CreateCompatibleDC(nullptr);
        }
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = static_cast<LONG>(width);
        // 负高度：DIB 首行在上，和渲染器读回来的像素顺序一致。
        info.bmiHeader.biHeight = -static_cast<LONG>(height);
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        layerBitmap_ = ::CreateDIBSection(
            layerDc_, &info, DIB_RGB_COLORS, &layerBits_, nullptr, 0);
        if (layerBitmap_ == nullptr || layerBits_ == nullptr) {
            return;
        }
        ::SelectObject(layerDc_, layerBitmap_);
        layerWidth_ = width;
        layerHeight_ = height;
    }

    std::memcpy(layerBits_, pixels.data(), needed);

    // 位置用客户区左上角的屏幕坐标；分层窗口的尺寸由这次位图给出。
    POINT destination{};
    ::ClientToScreen(handle_, &destination);
    const SIZE extent{static_cast<LONG>(width), static_cast<LONG>(height)};
    const POINT source{0, 0};
    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = 255;
    // 像素自带 alpha：让系统按每像素 alpha 与桌面合成。
    blend.AlphaFormat = AC_SRC_ALPHA;
    UPDATELAYEREDWINDOWINFO info{};
    info.cbSize = sizeof(info);
    info.pptDst = &destination;
    info.psize = &extent;
    info.hdcSrc = layerDc_;
    info.pptSrc = &source;
    info.pblend = &blend;
    info.dwFlags = ULW_ALPHA;
    const BOOL updated = ::UpdateLayeredWindowIndirect(handle_, &info);
    if (updated == FALSE) {
        jewel::log(jewel::LogLevel::Warning,
                   "UpdateLayeredWindowIndirect failed: " + std::to_string(::GetLastError()));
    }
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

void Win32Window::beginDrag() {
    win32BeginDrag(handle_);
}

void Win32Window::minimize() {
    if (handle_ != nullptr && !closed_) {
        ::ShowWindow(handle_, SW_MINIMIZE);
    }
}

void Win32Window::maximize() {
    if (handle_ != nullptr && !closed_) {
        ::ShowWindow(handle_, SW_MAXIMIZE);
    }
}

void Win32Window::restore() {
    if (handle_ != nullptr && !closed_) {
        ::ShowWindow(handle_, SW_RESTORE);
    }
}

bool Win32Window::isMaximized() const {
    return handle_ != nullptr && !closed_ && ::IsZoomed(handle_) != FALSE;
}

bool Win32Window::isMinimized() const {
    return handle_ != nullptr && !closed_ && ::IsIconic(handle_) != FALSE;
}

void Win32Window::showSystemMenu(Point screenPosition) {
    if (handle_ == nullptr || closed_) {
        return;
    }
    HMENU menu = ::GetSystemMenu(handle_, FALSE);
    if (menu == nullptr) {
        return;
    }
    // 菜单是系统提供的：条目启用/禁用由系统按当前窗口样式与状态更新，选中项也由
    // 系统执行。`TPM_RETURNCMD` 让菜单阻塞到选中或取消，再把命令交回窗口过程。
    POINT point{dipToPixels(screenPosition.x, dpiScale_),
                dipToPixels(screenPosition.y, dpiScale_)};
    const int command = ::TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y,
                                         0, handle_, nullptr);
    if (command != 0) {
        ::PostMessageW(handle_, WM_SYSCOMMAND, static_cast<WPARAM>(command), 0);
    }
}

void Win32Window::setImeCaretRect(Rect rect) {
    if (handle_ == nullptr) {
        return;
    }
    if (rect.isEmpty()) {
        // 没有光标：把候选窗的锚点清掉，输入法下次组合时会重新问位置。
        imeCaret_ = Rect{};
        hasImeCaret_ = false;
        return;
    }
    imeCaret_ = rect;
    hasImeCaret_ = true;
    applyImeCaret();
}

void Win32Window::setCursor(CursorShape shape) {
    if (cursor_ == shape) {
        return;
    }
    cursor_ = shape;
    if (handle_ == nullptr) {
        return;
    }
    // 形状变了要立刻生效：指针可能正停在窗口上，等下一次 WM_SETCURSOR 会看到一次闪变。
    // 指针不在客户区时不动它，免得影响别的窗口。
    POINT point{};
    RECT client{};
    if (::GetCursorPos(&point) != FALSE && ::ScreenToClient(handle_, &point) != FALSE &&
        ::GetClientRect(handle_, &client) != FALSE && ::PtInRect(&client, point) != FALSE) {
        ::SetCursor(::LoadCursorW(nullptr, cursorIdentifier(cursor_)));
    }
}

void Win32Window::applyImeCaret() {
    if (handle_ == nullptr || !hasImeCaret_) {
        return;
    }
    HIMC context = ::ImmGetContext(handle_);
    if (context == nullptr) {
        return;
    }
    // 光标矩形：DIP → 客户区像素。组合窗用客户区坐标，候选窗用屏幕坐标。
    const int left = dipToPixels(imeCaret_.x, dpiScale_);
    const int top = dipToPixels(imeCaret_.y, dpiScale_);
    const int lineHeight = (std::max)(dipToPixels(imeCaret_.height, dpiScale_), 1);

    // 组合字体：输入法拿它算行高与基线，再据此摆自己的窗口。高度对不上时，候选窗
    // 会与光标错开几像素，而且不同输入法的默认字号不同，错开量也各不相同。
    LOGFONTW font = messageFont();
    font.lfHeight = -lineHeight;
    ::ImmSetCompositionFontW(context, &font);

    // CFS_FORCE_POSITION：告诉输入法"光标就在这里，别自己挪"。用 CFS_POINT 时
    // 输入法可以重新安置组合窗，位置就会漂。
    COMPOSITIONFORM composition{};
    composition.dwStyle = CFS_FORCE_POSITION;
    composition.ptCurrentPos = POINT{left, top};
    ::ImmSetCompositionWindow(context, &composition);

    POINT below{left, top + lineHeight};
    ::ClientToScreen(handle_, &below);
    CANDIDATEFORM candidate{};
    // IMM32 只为下标 0 到 3 的候选窗保留位置；我们只需要第一个。
    candidate.dwIndex = 0;
    candidate.dwStyle = CFS_CANDIDATEPOS;
    candidate.ptCurrentPos = below;
    candidate.rcArea = RECT{below.x, below.y, below.x, below.y};
    ::ImmSetCandidateWindow(context, &candidate);
    ::ImmReleaseContext(handle_, context);
}

RECT Win32Window::screenCaretRect() const {
    POINT origin{dipToPixels(imeCaret_.x, dpiScale_), dipToPixels(imeCaret_.y, dpiScale_)};
    ::ClientToScreen(handle_, &origin);
    const int width = (std::max)(dipToPixels(imeCaret_.width, dpiScale_), 1);
    const int height = (std::max)(dipToPixels(imeCaret_.height, dpiScale_), 1);
    return RECT{origin.x, origin.y, origin.x + width, origin.y + height};
}

int Win32Window::resizeBorder() const noexcept {
    // 与系统给可缩放窗口的边框同宽：4 px 边框 + 4 px 内边距（96 DPI），按窗口 DPI 缩放。
    const int base = ::GetSystemMetrics(SM_CXSIZEFRAME) + ::GetSystemMetrics(SM_CXPADDEDBORDER);
    return (std::max)(static_cast<int>(std::lround(static_cast<float>(base) * dpiScale_)), 4);
}

std::optional<LRESULT> Win32Window::resizeHitTest(LPARAM lParam) const {
    if (handle_ == nullptr) {
        return std::nullopt;
    }
    // 最大化时不能缩放；还原状态下的左右与底部仍是非客户区，由系统自己判定，这里只
    // 补顶部那条被收进客户区的边。
    if ((::GetWindowLongPtrW(handle_, GWL_STYLE) & WS_MAXIMIZE) != 0) {
        return std::nullopt;
    }
    POINT point{static_cast<LONG>(static_cast<short>(LOWORD(lParam))),
                static_cast<LONG>(static_cast<short>(HIWORD(lParam)))};
    if (::ScreenToClient(handle_, &point) == FALSE) {
        return std::nullopt;
    }
    const int frame = resizeBorder();
    if (point.y >= frame) {
        return std::nullopt;
    }
    RECT bounds{};
    ::GetClientRect(handle_, &bounds);
    if (point.x < frame) {
        return HTTOPLEFT;
    }
    if (point.x >= bounds.right - frame) {
        return HTTOPRIGHT;
    }
    return HTTOP;
}

WindowCapabilities Win32Window::capabilities() const {
    return win32WindowCapabilities();
}

void Win32Window::setCornerPreference(WindowCornerPreference preference) {
    win32SetCornerPreference(handle_, preference);
}

void Win32Window::setBackdrop(WindowBackdrop backdrop) {
    win32SetBackdrop(handle_, backdrop);
}

void Win32Window::setDarkTitleBar(bool dark) {
    win32SetDarkTitleBar(handle_, dark);
}

void Win32Window::setBorderColor(std::uint32_t argb, bool enabled) {
    win32SetBorderColor(handle_, argb, enabled);
}

} // namespace jewel::platform::win32
