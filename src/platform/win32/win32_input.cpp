#include "win32_internal.hpp"

#include <cmath>
#include <cstdint>

namespace jewel::platform::win32 {

namespace {

float positionInDip(int pixels, float dpiScale) noexcept {
    return pixelsToDip(static_cast<float>(pixels), dpiScale);
}

} // namespace

KeyCode keyCodeFromVirtualKey(UINT virtualKey) noexcept {
    const auto offset = [](KeyCode base, UINT delta) {
        return static_cast<KeyCode>(static_cast<std::uint16_t>(base) +
                                    static_cast<std::uint16_t>(delta));
    };

    if (virtualKey >= 'A' && virtualKey <= 'Z') {
        return offset(KeyCode::A, virtualKey - 'A');
    }
    if (virtualKey >= '0' && virtualKey <= '9') {
        return offset(KeyCode::Digit0, virtualKey - '0');
    }
    if (virtualKey >= VK_F1 && virtualKey <= VK_F12) {
        return offset(KeyCode::F1, virtualKey - VK_F1);
    }
    if (virtualKey >= VK_NUMPAD0 && virtualKey <= VK_NUMPAD9) {
        return offset(KeyCode::Numpad0, virtualKey - VK_NUMPAD0);
    }

    switch (virtualKey) {
    case VK_ESCAPE:
        return KeyCode::Escape;
    case VK_TAB:
        return KeyCode::Tab;
    case VK_CAPITAL:
        return KeyCode::CapsLock;
    case VK_SPACE:
        return KeyCode::Space;
    case VK_RETURN:
        return KeyCode::Enter;
    case VK_BACK:
        return KeyCode::Backspace;
    case VK_LEFT:
        return KeyCode::Left;
    case VK_RIGHT:
        return KeyCode::Right;
    case VK_UP:
        return KeyCode::Up;
    case VK_DOWN:
        return KeyCode::Down;
    case VK_HOME:
        return KeyCode::Home;
    case VK_END:
        return KeyCode::End;
    case VK_PRIOR:
        return KeyCode::PageUp;
    case VK_NEXT:
        return KeyCode::PageDown;
    case VK_INSERT:
        return KeyCode::Insert;
    case VK_DELETE:
        return KeyCode::Delete;
    case VK_LSHIFT:
        return KeyCode::ShiftLeft;
    case VK_RSHIFT:
        return KeyCode::ShiftRight;
    case VK_LCONTROL:
        return KeyCode::ControlLeft;
    case VK_RCONTROL:
        return KeyCode::ControlRight;
    case VK_LMENU:
        return KeyCode::AltLeft;
    case VK_RMENU:
        return KeyCode::AltRight;
    case VK_LWIN:
        return KeyCode::LeftWindows;
    case VK_RWIN:
        return KeyCode::RightWindows;
    case VK_APPS:
        return KeyCode::Menu;
    case VK_SNAPSHOT:
        return KeyCode::PrintScreen;
    case VK_SCROLL:
        return KeyCode::ScrollLock;
    case VK_PAUSE:
        return KeyCode::Pause;
    case VK_NUMLOCK:
        return KeyCode::NumLock;
    case VK_ADD:
        return KeyCode::NumpadAdd;
    case VK_SUBTRACT:
        return KeyCode::NumpadSubtract;
    case VK_MULTIPLY:
        return KeyCode::NumpadMultiply;
    case VK_DIVIDE:
        return KeyCode::NumpadDivide;
    case VK_DECIMAL:
        return KeyCode::NumpadDecimal;
    case VK_OEM_1:
        return KeyCode::OemSemicolon;
    case VK_OEM_PLUS:
        return KeyCode::OemPlus;
    case VK_OEM_COMMA:
        return KeyCode::OemComma;
    case VK_OEM_MINUS:
        return KeyCode::OemMinus;
    case VK_OEM_PERIOD:
        return KeyCode::OemPeriod;
    case VK_OEM_2:
        return KeyCode::OemQuestion;
    case VK_OEM_3:
        return KeyCode::OemTilde;
    case VK_OEM_4:
        return KeyCode::OemOpenBrackets;
    case VK_OEM_5:
        return KeyCode::OemBackslash;
    case VK_OEM_6:
        return KeyCode::OemCloseBrackets;
    case VK_OEM_7:
        return KeyCode::OemQuote;
    default:
        return KeyCode::Unknown;
    }
}

Modifier InputTranslator::modifierState() noexcept {
    Modifier modifiers = Modifier::None;
    if ((::GetKeyState(VK_SHIFT) & 0x8000) != 0) {
        modifiers = modifiers | Modifier::Shift;
    }
    if ((::GetKeyState(VK_CONTROL) & 0x8000) != 0) {
        modifiers = modifiers | Modifier::Control;
    }
    if ((::GetKeyState(VK_MENU) & 0x8000) != 0) {
        modifiers = modifiers | Modifier::Alt;
    }
    if (((::GetKeyState(VK_LWIN) | ::GetKeyState(VK_RWIN)) & 0x8000) != 0) {
        modifiers = modifiers | Modifier::Windows;
    }
    if ((::GetKeyState(VK_CAPITAL) & 0x0001) != 0) {
        modifiers = modifiers | Modifier::CapsLock;
    }
    return modifiers;
}

std::optional<PointerEvent> InputTranslator::pointerEvent(HWND window, UINT message, WPARAM wParam,
                                                          LPARAM lParam) const {
    PointerEvent event;
    event.modifiers = modifierState();

    int x = GET_X_LPARAM(lParam);
    int y = GET_Y_LPARAM(lParam);

    switch (message) {
    case WM_MOUSEMOVE:
        event.action = PointerAction::Move;
        break;
    case WM_LBUTTONDOWN:
        event.action = PointerAction::Down;
        event.button = PointerButton::Left;
        break;
    case WM_LBUTTONUP:
        event.action = PointerAction::Up;
        event.button = PointerButton::Left;
        break;
    case WM_RBUTTONDOWN:
        event.action = PointerAction::Down;
        event.button = PointerButton::Right;
        break;
    case WM_RBUTTONUP:
        event.action = PointerAction::Up;
        event.button = PointerButton::Right;
        break;
    case WM_MBUTTONDOWN:
        event.action = PointerAction::Down;
        event.button = PointerButton::Middle;
        break;
    case WM_MBUTTONUP:
        event.action = PointerAction::Up;
        event.button = PointerButton::Middle;
        break;
    case WM_XBUTTONDOWN:
    case WM_XBUTTONUP:
        event.action = message == WM_XBUTTONDOWN ? PointerAction::Down : PointerAction::Up;
        event.button = GET_XBUTTON_WPARAM(wParam) == XBUTTON1 ? PointerButton::X1
                                                              : PointerButton::X2;
        break;
    case WM_MOUSEWHEEL: {
        event.action = PointerAction::Wheel;
        event.wheelDelta = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) /
                           static_cast<float>(WHEEL_DELTA);
        // Wheel messages carry screen coordinates.
        if (window != nullptr) {
            POINT point{x, y};
            ::ScreenToClient(window, &point);
            x = point.x;
            y = point.y;
        }
        break;
    }
    default:
        return std::nullopt;
    }

    event.position = Point{positionInDip(x, dpiScale_), positionInDip(y, dpiScale_)};
    return event;
}

std::optional<KeyEvent> InputTranslator::keyEvent(UINT message, WPARAM wParam,
                                                  LPARAM lParam) const {
    KeyEvent event;
    event.modifiers = modifierState();
    event.code = keyCodeFromVirtualKey(static_cast<UINT>(wParam));

    switch (message) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        event.action = KeyAction::Down;
        event.repeat = (lParam & (1LL << 30)) != 0;
        break;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        event.action = KeyAction::Up;
        break;
    default:
        return std::nullopt;
    }
    return event;
}

std::optional<TextEvent> InputTranslator::textEvent(UINT message, WPARAM wParam) {
    if (message != WM_CHAR && message != WM_SYSCHAR) {
        return std::nullopt;
    }

    const wchar_t unit = static_cast<wchar_t>(wParam);
    std::wstring text;

    if (unit >= 0xD800 && unit <= 0xDBFF) {
        pendingHighSurrogate_ = unit;
        return std::nullopt;
    }
    if (unit >= 0xDC00 && unit <= 0xDFFF) {
        if (!pendingHighSurrogate_.has_value()) {
            return std::nullopt;
        }
        text.push_back(*pendingHighSurrogate_);
        text.push_back(unit);
        pendingHighSurrogate_.reset();
    } else {
        pendingHighSurrogate_.reset();
        text.push_back(unit);
    }

    TextEvent event;
    event.text = toUtf8(text);
    return event;
}

} // namespace jewel::platform::win32
