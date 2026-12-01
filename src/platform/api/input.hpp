#pragma once

#include <cstdint>
#include <string>

#include <platform/api/display.hpp>

namespace jewel::platform {

enum class PointerAction { Down, Up, Move, Enter, Leave, Wheel };
enum class PointerButton { None, Left, Right, Middle, X1, X2 };

enum class Modifier : std::uint32_t {
    None = 0,
    Shift = 1u << 0,
    Control = 1u << 1,
    Alt = 1u << 2,
    Windows = 1u << 3,
    CapsLock = 1u << 4,
};

constexpr Modifier operator|(Modifier lhs, Modifier rhs) noexcept {
    return static_cast<Modifier>(static_cast<std::uint32_t>(lhs) |
                                 static_cast<std::uint32_t>(rhs));
}

constexpr bool hasModifier(Modifier set, Modifier flag) noexcept {
    return (static_cast<std::uint32_t>(set) & static_cast<std::uint32_t>(flag)) != 0;
}

enum class KeyAction { Down, Up };

enum class KeyCode : std::uint16_t {
    Unknown = 0,
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Digit0, Digit1, Digit2, Digit3, Digit4, Digit5, Digit6, Digit7, Digit8, Digit9,
    Escape, Tab, CapsLock, Space, Enter, Backspace,
    Left, Right, Up, Down, Home, End, PageUp, PageDown, Insert, Delete,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    ShiftLeft, ShiftRight, ControlLeft, ControlRight, AltLeft, AltRight,
    LeftWindows, RightWindows, Menu, PrintScreen, ScrollLock, Pause, NumLock,
    Numpad0, Numpad1, Numpad2, Numpad3, Numpad4, Numpad5, Numpad6, Numpad7, Numpad8, Numpad9,
    NumpadAdd, NumpadSubtract, NumpadMultiply, NumpadDivide, NumpadDecimal, NumpadEnter,
    OemSemicolon, OemPlus, OemComma, OemMinus, OemPeriod, OemQuestion, OemTilde,
    OemOpenBrackets, OemCloseBrackets, OemQuote, OemBackslash
};

struct PointerEvent {
    PointerAction action = PointerAction::Move;
    PointerButton button = PointerButton::None;
    Point position{};              // client area, device-independent pixels
    float wheelDelta = 0.0f;       // in notches (positive == away from the user)
    Modifier modifiers = Modifier::None;
};

struct KeyEvent {
    KeyAction action = KeyAction::Down;
    KeyCode code = KeyCode::Unknown;
    Modifier modifiers = Modifier::None;
    bool repeat = false;
};

struct TextEvent {
    std::string text;              // UTF-8
};

struct FocusEvent {
    bool focused = false;
};

/// Receives translated input on the window's owning thread, in arrival order.
class IInputSink {
public:
    IInputSink() = default;
    IInputSink(const IInputSink&) = delete;
    IInputSink& operator=(const IInputSink&) = delete;
    virtual ~IInputSink() = default;

    virtual void onPointerEvent(const PointerEvent& event) = 0;
    virtual void onKeyEvent(const KeyEvent& event) = 0;
    virtual void onTextEvent(const TextEvent& event) = 0;
    virtual void onFocusEvent(const FocusEvent& event) = 0;
    virtual void onDpiChanged(float dpiScale) = 0;
    virtual void onResized(Size size) = 0;
    virtual void onCloseRequested() = 0;
};

} // namespace jewel::platform
